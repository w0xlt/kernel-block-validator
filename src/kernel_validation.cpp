#include "kernel_validation.h"

#include <kernel/bitcoinkernel.h>   // libbitcoinkernel C API
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

    // --- small helpers -----------------------------------------------------------

    static std::vector<unsigned char> hex_to_bytes(const std::string& h)
    {
        auto nyb = [](char c)->int{
            if (c>='0'&&c<='9') return c-'0';
            if (c>='a'&&c<='f') return c-'a'+10;
            if (c>='A'&&c<='F') return c-'A'+10;
            return -1;
        };
        if (h.size() % 2) throw std::runtime_error("hex: odd length");
        std::vector<unsigned char> out; out.reserve(h.size()/2);
        for (size_t i=0;i<h.size();i+=2) {
            int hi = nyb(h[i]), lo = nyb(h[i+1]);
            if (hi < 0 || lo < 0) throw std::runtime_error("hex: invalid char");
            out.push_back(static_cast<unsigned char>((hi << 4) | lo));
        }
        return out;
    }

    static bool ends_with_ci(std::string_view s, std::string_view suf) {
        if (s.size() < suf.size()) return false;
        auto a = s.substr(s.size()-suf.size());
        for (size_t i = 0; i < suf.size(); ++i) {
            // cast to unsigned char before tolower() to avoid UB on negative char
            const auto ac = static_cast<unsigned char>(a[i]);
            const auto sc = static_cast<unsigned char>(suf[i]);
            if (std::tolower(ac) != std::tolower(sc)) return false;
        }
        return true;
    }

    static btck_ChainType deduce_chain_from_datadir(const std::string& datadir)
    {
        // Heuristics based on common datadir names:
        //   ~/.bitcoin                 => MAINNET
        //   ~/.bitcoin/testnet4        => TESTNET_4
        //   ~/.bitcoin/signet          => SIGNET
        //   ~/.bitcoin/regtest         => REGTEST
        // Works similarly on Windows paths.
        if (ends_with_ci(datadir, "/regtest") || ends_with_ci(datadir, "\\regtest")) return btck_ChainType_REGTEST;
        if (ends_with_ci(datadir, "/signet")  || ends_with_ci(datadir, "\\signet"))  return btck_ChainType_SIGNET;
        if (ends_with_ci(datadir, "/testnet4")|| ends_with_ci(datadir, "\\testnet4")
        || ends_with_ci(datadir, "/testnet") || ends_with_ci(datadir, "\\testnet")) return btck_ChainType_TESTNET_4;
        return btck_ChainType_MAINNET;
    }

    static const char* mode_to_cstr(uint8_t m)
    {
        switch (m) {
            case btck_ValidationMode_VALID:          return "VALID";
            case btck_ValidationMode_INVALID:        return "INVALID";
            case btck_ValidationMode_INTERNAL_ERROR: return "INTERNAL_ERROR";
        }
        return "UNKNOWN";
    }

    static const char* result_to_cstr(uint32_t r)
    {
        switch (r) {
            case btck_BlockValidationResult_UNSET:          return "UNSET";
            case btck_BlockValidationResult_CONSENSUS:      return "CONSENSUS";
            case btck_BlockValidationResult_CACHED_INVALID: return "CACHED_INVALID";
            case btck_BlockValidationResult_INVALID_HEADER: return "INVALID_HEADER";
            case btck_BlockValidationResult_MUTATED:        return "MUTATED";
            case btck_BlockValidationResult_MISSING_PREV:   return "MISSING_PREV";
            case btck_BlockValidationResult_INVALID_PREV:   return "INVALID_PREV";
            case btck_BlockValidationResult_TIME_FUTURE:    return "TIME_FUTURE";
            case btck_BlockValidationResult_HEADER_LOW_WORK:return "HEADER_LOW_WORK";
        }
        return "UNKNOWN";
    }

    struct Verdict {
        uint8_t  mode{btck_ValidationMode_INTERNAL_ERROR};
        uint32_t reason{btck_BlockValidationResult_UNSET};
        bool     got_callback{false};
    };

    static void on_block_checked(void* user, btck_Block* /*blk*/, const btck_BlockValidationState* st)
    {
        auto* v = static_cast<Verdict*>(user);
        v->mode   = btck_block_validation_state_get_validation_mode(st);
        v->reason = btck_block_validation_state_get_block_validation_result(st);
        v->got_callback = true;
    }

}

void kernel_block_validation(const std::string& blk_hex, const std::string& datadir)
{
    // 1) Decode
    const auto raw = hex_to_bytes(blk_hex);

    // 2) Context with chain params + validation callback
    btck_ContextOptions* opts = btck_context_options_create();
    if (!opts) throw std::runtime_error("kernel: failed to create ContextOptions");

    const btck_ChainType chain = deduce_chain_from_datadir(datadir);
    btck_ChainParameters* params = btck_chain_parameters_create(chain);
    if (!params) { btck_context_options_destroy(opts); throw std::runtime_error("kernel: failed to create ChainParameters"); }
    btck_context_options_set_chainparams(opts, params);
    btck_chain_parameters_destroy(params); // options keep an internal copy

    Verdict verdict;
    btck_ValidationInterfaceCallbacks vi{};
    vi.user_data = &verdict;
    vi.user_data_destroy = nullptr;
    vi.block_checked = &on_block_checked; // critical: this is where full validity is reported
    btck_context_options_set_validation_interface(opts, vi);

    btck_Context* ctx = btck_context_create(opts);
    btck_context_options_destroy(opts);
    if (!ctx) throw std::runtime_error("kernel: failed to create Context (sanity checks failed)");

    // 3) Chainstate manager on the given datadir (+/blocks)
    namespace fs = std::filesystem;
    const std::string data_dir   = fs::path(datadir).string();
    const std::string blocks_dir = (fs::path(datadir) / "blocks").string();

    btck_ChainstateManagerOptions* cm_opts =
        btck_chainstate_manager_options_create(ctx, data_dir.c_str(), data_dir.size(),
                                                    blocks_dir.c_str(), blocks_dir.size());
    if (!cm_opts) { btck_context_destroy(ctx); throw std::runtime_error("kernel: failed to create ChainstateManagerOptions"); }

    // If you ever want a throwaway in‑memory run, you could uncomment these:
    // btck_chainstate_manager_options_update_block_tree_db_in_memory(cm_opts, 1);
    // btck_chainstate_manager_options_update_chainstate_db_in_memory(cm_opts, 1);

    btck_ChainstateManager* chainman = btck_chainstate_manager_create(cm_opts);
    btck_chainstate_manager_options_destroy(cm_opts);
    if (!chainman) { btck_context_destroy(ctx); throw std::runtime_error("kernel: failed to create ChainstateManager (load/verify failed)"); }

    // 4) Parse block + process & validate
    btck_Block* block = btck_block_create(raw.data(), raw.size());
    if (!block) {
        btck_chainstate_manager_destroy(chainman);
        btck_context_destroy(ctx);
        throw std::runtime_error("kernel: failed to parse block");
    }

    int new_block_flag = 0;
    int rc = btck_chainstate_manager_process_block(chainman, block, &new_block_flag);
    (void)rc; // return code indicates processing attempt, not validity per se

    // 5) Emit a concise verdict
    if (!verdict.got_callback) {
        std::cout << "[kernel] BlockChecked callback not received (no verdict)\n";
    } else {
        std::cout << "[kernel] verdict=" << mode_to_cstr(verdict.mode)
                  << " reason=" << result_to_cstr(verdict.reason)
                  << " new_block=" << (new_block_flag ? "1" : "0") << "\n";
        if (verdict.mode == btck_ValidationMode_INVALID &&
            (verdict.reason == btck_BlockValidationResult_INVALID_HEADER ||
             verdict.reason == btck_BlockValidationResult_HEADER_LOW_WORK)) {
            std::cout << "[kernel] note: this is expected for an *unsolved* candidate block (insufficient PoW).\n";
        }
    }

    // 6) Cleanup
    btck_block_destroy(block);
    btck_chainstate_manager_destroy(chainman);
    btck_context_destroy(ctx);
}