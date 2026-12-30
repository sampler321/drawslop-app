# Parts of others

The source here is Drawslop's own, except for what is named below. No fonts come with it: letters are drawn with the font of the system. The icons in `src/ui.blood`, the brush tips, papers and textures are made for Drawslop, the last three by code. No brush files, tips or textures out of sets of others are in it.

Some numbers in the source are measurements of how Photoshop, Illustrator and Fresco behave (how soft a round tip is, how two colours mix), made by painting in them and looking at the result, so that imported brushes look right. They are marked where they stand.

Drawslop's reading and writing of brush and drawing files of other programs is its own work.

## In the finished Linux app: the C++ library of GCC

Parts of libstdc++ and libgcc are inside the downloads for Linux. They come under the GNU General Public License, version 3, with the GCC Runtime Library Exception, version 3.1, which lets a program that uses them go under its own terms. Copyright © Free Software Foundation, Inc. The source: <https://gcc.gnu.org>.

## In the finished app: Blood

The app is compiled with [Blood](https://github.com/anomalyco/blood), and parts of its standard library end up in it.

```text
MIT License

Copyright (c) 2026 Anomaly

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

The standard library names these sources for parts the app may use:

- Unicode character tables: Copyright © 1991-2026 Unicode, Inc., Unicode License V3, below.
- Packing of files (deflate), written after Zstandard, Copyright (c) Meta Platforms, Inc. and affiliates, BSD License, and libdeflate, Copyright 2016 Eric Biggers, Copyright 2024 Google LLC, MIT License.
- Some mathematics, after musl, Copyright © 2005-2020 Rich Felker, et al., MIT License, and FDLIBM, Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved: "Developed at SunPro, a Sun Microsystems, Inc. business. Permission to use, copy, modify, and distribute this software is freely granted, provided that this notice is preserved."

The full texts are in Blood's [THIRD-PARTY-NOTICES.md](https://github.com/anomalyco/blood/blob/v0.0.22/THIRD-PARTY-NOTICES.md). The BSD License of Zstandard:

```text
BSD License

For Zstandard software

Copyright (c) Meta Platforms, Inc. and affiliates. All rights reserved.

Redistribution and use in source and binary forms, with or without modification,
are permitted provided that the following conditions are met:

 * Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

 * Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

 * Neither the name Facebook, nor Meta, nor the names of its contributors may
   be used to endorse or promote products derived from this software without
   specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

```text
UNICODE LICENSE V3

COPYRIGHT AND PERMISSION NOTICE

Copyright © 1991-2026 Unicode, Inc.

NOTICE TO USER: Carefully read the following legal agreement. BY
DOWNLOADING, INSTALLING, COPYING OR OTHERWISE USING DATA FILES, AND/OR
SOFTWARE, YOU UNEQUIVOCALLY ACCEPT, AND AGREE TO BE BOUND BY, ALL OF THE
TERMS AND CONDITIONS OF THIS AGREEMENT. IF YOU DO NOT AGREE, DO NOT
DOWNLOAD, INSTALL, COPY, DISTRIBUTE OR USE THE DATA FILES OR SOFTWARE.

Permission is hereby granted, free of charge, to any person obtaining a
copy of data files and any associated documentation (the "Data Files") or
software and any associated documentation (the "Software") to deal in the
Data Files or Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, and/or sell
copies of the Data Files or Software, and to permit persons to whom the
Data Files or Software are furnished to do so, provided that either (a)
this copyright and permission notice appear with all copies of the Data
Files or Software, or (b) this copyright and permission notice appear in
associated Documentation.

THE DATA FILES AND SOFTWARE ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY
KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF
THIRD PARTY RIGHTS.

IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE
BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES,
OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THE DATA
FILES OR SOFTWARE.

Except as contained in this notice, the name of a copyright holder shall
not be used in advertising or otherwise to promote the sale, use or other
dealings in these Data Files or Software without prior written
authorization of the copyright holder.
```

## Used to build, not in the source here

- Windows: the C++ runtime of Visual Studio is linked in, under Microsoft's terms for it. The installer is made with NSIS (zlib/libpng licence).
- Android: `libc++` of the NDK is linked in (Apache License 2.0 with LLVM exceptions). Shaders are translated with glslang and SPIRV-Cross; neither is in the app.
- iPad: only what Apple's systems bring.

## In the Linux version

The window, pen, font and file code in `native/linux/` was first written by [cinderflaer](https://github.com/cinderflaer) and is under the licence of the project.

The released programs hold libpng, libjpeg-turbo and zlib; their texts are in the folder `licenses` next to the program. This software is based in part on the work of the Independent JPEG Group. The AppImage starts with the [AppImage runtime](https://github.com/AppImage/type2-runtime), MIT License. Everything else (Wayland, OpenGL ES, xkbcommon, FreeType, Fontconfig) is the one of your system.
