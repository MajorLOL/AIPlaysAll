# FFmpeg 9.0 headers

The public headers of FFmpeg 9.0 (libavcodec 63, libavformat 63, libavutil 61,
libswscale 10, libswresample 7), only the ones that
`SerialPrograms/Source/AIPlaysAll/AIPlaysAll_DirectStream.cpp` includes, directly or
through other headers. Unmodified.

They are only used to compile against the FFmpeg libraries that Qt Multimedia
already ships next to the program (`avcodec-63.dll`, `avformat-63.dll`,
`avutil-61.dll`, `swscale-10.dll`, `swresample-7.dll`, FFmpeg 9.0.2 in Qt 6.12.1).
Nothing is linked: the program loads those libraries at run time (QLibrary), so
they stay separate, replaceable libraries as the LGPL asks.

- Source: FFmpeg 9.0.2, https://ffmpeg.org/releases/ffmpeg-9.0.2.tar.gz (the
  headers were taken from the conda-forge package `ffmpeg-9.0.2-lgpl_he33496b_808`,
  win-64).
- License: GNU Lesser General Public License version 2.1 or later, see
  `COPYING.LGPLv2.1`. Copyright the FFmpeg developers, https://ffmpeg.org/.

To update: take the same files of the new FFmpeg version that Qt brings, and
check that the major versions (`LIBAVCODEC_VERSION_MAJOR` and the others) match
the DLLs: the program refuses libraries of another major version.
