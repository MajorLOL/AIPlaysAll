# OpenH264 2.6 headers

The public headers of Cisco's OpenH264 2.6.0 (`codec/api/wels/` of
https://github.com/cisco/openh264, tag v2.6.0), unmodified.

They are only used to compile against an OpenH264 library that is already on
the computer (`libopenh264.so.8`, `.so.7`, ... from the system's packages, or
Cisco's own binary next to the program): AIPlaysAll does not ship OpenH264.
`SerialPrograms/Source/AIPlaysAll/AIPlaysAll_OpenH264.cpp` loads it at run time
(QLibrary) on Linux, as the H.264 encoder on the processor for the stream to
Twitch without OBS when the graphics chip has none (NVIDIA, Intel/AMD VAAPI).

Older libraries (2.0 to 2.5) have a smaller `SLayerBSInfo` (no `rPsnr`);
`AIPlaysAll_OpenH264.cpp` reads their answer with that layout. Everything else
that it uses is the same since 2.0.

- License: BSD 2-Clause, see `LICENSE`. Copyright (c) 2013, Cisco Systems.
