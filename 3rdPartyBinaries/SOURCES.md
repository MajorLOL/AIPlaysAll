# Where the files of 3rdPartyBinaries come from

These files came in with the snapshot of the fork (Pokémon Automation's `Arduino-Source` at build 102). Pokémon Automation keeps them in its repository: the Discord files that it keeps there as well are fetched from commit `743ac0d225d1d7a756d4b861e901c0fc4217eaee` of that repository by `SerialPrograms/cmake/FetchDiscordBinaries.cmake`. The files below were not checked again against that commit; their hash is what this repository has had since the snapshot.

| File | What | Version |
| --- | --- | --- |
| `SDL3.dll`, `SDL3.lib` | SDL (game controllers), from `SDL3-devel-3.4.22-VC.zip` of [its release](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22) | 3.4.22 |
| `onnxruntime.dll`, `onnxruntime.lib`, `onnxruntime_providers_shared.*` | ONNX Runtime (Windows) | 1.23.2 (build 20250926) |
| `onnxruntime-osx-arm64-1.23.2.tgz`, `onnxruntime-osx-x86_64-1.23.2.tgz` | ONNX Runtime (macOS) | 1.23.2 |
| `opencv_world4120*.lib`, `opencv_world4120*.zip` | OpenCV (`d`: debug) | 4.12.0 |
| `tesseractPA.dll`, `tesseractPA.lib` | Pokémon Automation's build of Tesseract | 4.1.1 |
| `dpp-cacert.pem` | Mozilla's root certificates, as curl publishes them (see `dpp-cacert.md`) | |

`SHA256SUMS.txt` has the SHA-256 of each file. The Windows build checks them before it builds (`sha256sum --check`), and it fails on a file that is changed, missing or not on the list. To take another version on purpose: replace the file, write its new hash in `SHA256SUMS.txt` (`sha256sum <file>`), and change the table above.
