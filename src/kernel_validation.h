#pragma once
#include <string>

/**
 * Validate a serialized block (hex) against the UTXO set in the given datadir.
 *
 * - Uses libbitcoinkernel’s chainstate to do full consensus validation.
 * - Prints a concise verdict (VALID / INVALID / INTERNAL_ERROR) and reason.
 * - Chooses chain params (mainnet/testnet4/signet/regtest) heuristically from the datadir suffix.
 *
 * Throws std::runtime_error on setup errors (e.g., unable to load chainstate).
 */
void kernel_block_validation(const std::string& blk_hex, const std::string& datadir);
