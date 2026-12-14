# Mobile: the phone's side of AIPlaysAll

AIPlaysAll plays Pokémon GO on an Android phone that is plugged into the computer's USB (since 12 December 2026 the
only way; a Raspberry Pi is no longer offered for the phone). AIPlaysAll gets the picture and gives the taps itself, and
looks and decides (the C++ in
`SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonGo*`). See [the Auto play guide](../docs/GO-AUTOPLAY.md).

> **Read this first.** Automating Pokémon GO is against Niantic's Terms of Service. Accounts that use it can be warned,
> suspended or banned. Use it at your own risk, on an account you can afford to lose. See [DISCLAIMER.md](DISCLAIMER.md).

This folder began as the repository [pokemon-go-automation](https://github.com/MajorLOL/pokemon-go-automation): a
Python bot that did everything on the Pi. Everything it did was ported to C++, held to its answers, and on
12 December 2026 the Python bot was removed. What is left here:

| Path | What |
|---|---|
| `agent/` | The agent for a phone on a Raspberry Pi (Python, standard library only): picture, taps, models, updates. Since 12 December 2026 the phone is on the computer's USB and AIPlaysAll is that agent itself (`AIPlaysAll_PhoneUsb.cpp`, the same protocol); this one is kept for an older Pi (`bash agent/install-agent.sh`) and for the program's `--mobile-test`. See [agent/README.md](agent/README.md). |
| `agent/make-models.sh` | Makes the ONNX models on an older Pi from the networks of RegiBot (run by `install-agent.sh`). AIPlaysAll itself downloads the same models from the release `go-models-1`, made by the workflow `aiplaysall-go-models.yml`. |
| `models/` | `anchors.npz` (derived from RegiBot, used to make the models) and `battle_data.json` (from PvPoke, built into AIPlaysAll). |
| `tools/convert_models_to_onnx.py` | Turns RegiBot's TFLite networks into the ONNX files that AIPlaysAll runs (the workflow `aiplaysall-go-models.yml`, the Windows build and an older Pi use it). |
| `tools/build_battle_data.py` | Makes `models/battle_data.json` again from the open PvPoke data. |
| `tools/autoplay_guide.py`, `tools/autoplay_pictures.py` | Make `docs/GO-AUTOPLAY*.md` from the C++ code, and the small pictures of its steps. |
| `tests/fixtures/` | The answers of the Python bot (`*_golden.json*`, recordings of fights and screens), frozen: `--mobile-test` of AIPlaysAll holds the C++ to them. |
| `tests/test_autoplay_guide.py` | Checks that the guide is what `autoplay_guide.py` makes now. |

Tests: `python3 -m unittest discover -s agent/tests` and `python3 -m unittest discover -s tests`, run by
[mobile-python.yml](../.github/workflows/mobile-python.yml); the C++ is checked by `--mobile-test` in the Windows build.

## Credits and license

- [RegiBot](https://github.com/Juancavr6/RegiBot) by Juancavr6 (MIT): the trained models and the anchors. See [`NOTICE.md`](NOTICE.md).
- [PvPoke](https://github.com/pvpoke/pvpoke) (MIT): the Pokémon, move and type data behind the battle engine. See [`NOTICE.md`](NOTICE.md).
- This folder is released under the [MIT License](LICENSE).
