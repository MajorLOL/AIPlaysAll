# Branding

The pictures of AIPlaysAll's Twitch channel ([twitch.tv/aiplaysall](https://www.twitch.tv/aiplaysall)) and of this repository's social preview, in the blue logo (four direction keys around a play button, `#4C8DFF`).

| File | Where | Size |
| --- | --- | --- |
| `profile.png` | Twitch profile picture (shown round, so only the logo) | 800 x 800 |
| `banner.png` | Twitch profile banner | 1200 x 480 |
| `offline.png` | Twitch video player banner (offline) | 1920 x 1080 |
| `panel-*.png` | Twitch panels under the stream: How it works, Commands, Rules, Privacy | 640 x 200 |
| `github-social.png` | GitHub social preview (Settings > General) | 1280 x 640 |

To make them again: `python3 make.py out` writes an HTML page per picture and `out/jobs.json`, then `node shot.js out/jobs.json` (Playwright) takes the screenshots. The fonts come from `SerialPrograms/Source/AIPlaysAll/Resources` (Jersey 20, Fredoka).

The text of the Privacy panel is in [docs/STREAMING.md](../STREAMING.md#privacy-of-viewers).
