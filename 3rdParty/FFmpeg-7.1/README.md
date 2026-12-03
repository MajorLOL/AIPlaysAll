# FFmpeg 7.1 headers

The public headers of FFmpeg 7.1 (libavcodec 61, libavformat 61, libavutil 59,
libswscale 8, libswresample 5), only the ones that
`SerialPrograms/Source/AIPlaysAll/AIPlaysAll_DirectStream.cpp` includes, directly or
through other headers. Unmodified.

They are only used to compile against the FFmpeg libraries that Qt Multimedia
already ships next to the program (`avcodec-61.dll`, `avformat-61.dll`,
`avutil-59.dll`, `swscale-8.dll`, `swresample-5.dll`, FFmpeg n7.1.2 in Qt 6.10.2).
Nothing is linked: the program loads those libraries at run time (QLibrary), so
they stay separate, replaceable libraries as the LGPL asks.

- Source: FFmpeg 7.1.1, https://ffmpeg.org/releases/ffmpeg-7.1.1.tar.xz (the
  headers were taken from the conda-forge package `ffmpeg-7.1.1-lgpl_hf3bc211_603`,
  win-64). FFmpeg 7.1.2 is a bug-fix release of the same
  branch: the same major versions and structures.
- License: GNU Lesser General Public License version 2.1 or later, see
  `COPYING.LGPLv2.1`. Copyright the FFmpeg developers, https://ffmpeg.org/.

To update: take the same files of the new FFmpeg version that Qt brings, and
check that the major versions (`LIBAVCODEC_VERSION_MAJOR` and the others) match
the DLLs: the program refuses libraries of another major version.
