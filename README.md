# kernel-block-validator

1. `sudo apt install cmake git ninja`
2. `git clone https://github.com/w0xlt/kernel-block-validator.git`
3. Add the following `CMakeUserPresets.json`:
```json
{
    "version": 2,
    "configurePresets": [
      {
        "name": "default",
        "generator": "Ninja",
        "binaryDir": "${sourceDir}/build",
        "cacheVariables": {
          "BITCOIN_KERNEL_LIB": "<bitcoin_dir>/build/lib/libbitcoinkernel.a",
          "BITCOIN_KERNEL_INCLUDE_DIR": "<bitcoin_dir>/src"
        }
      }
    ]
  }
````
6. `cmake --preset=default`
7. `cmake --build build -j`
8. `./build/kernel_validate --hex <block_hex_file> --datadir <btc_datadir>`