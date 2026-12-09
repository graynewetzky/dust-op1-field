# Third-party components

DUST's own code, documentation and pictures are under [LICENSE](LICENSE) (MIT). It contains no samples.

## Built against and running on

| Component | Use | License | In this repository? |
| --- | --- | --- | --- |
| **open-field** (https://github.com/LaP0573/open-field), "open-field contributors" | The pack format, the base API header `module/build_r6e_card.h` (compiled against; its declarations are part of the compiled pack), the build tool `tools/pack_build.py`, and `base.pack`, the shared pack DUST needs on the unit; the page test also compiles the base's own painting helpers | MIT (text below) | **No.** Fetched at a pinned commit by the build (BUILDING.md). `base.pack` is installed by the open-field install page |
| **open-xy** (https://github.com/etcetc000/open-xy), "Open-XY contributors" | The Blackfin GCC/binutils toolchain used by the build tool | MIT for open-xy; the toolchain is GPL-3.0-or-later (GCC and binutils; libgcc under the GCC Runtime Library Exception) | **No.** Fetched by the user |

The compiled pack contains only DUST's code and the open-field card layout; it links no libgcc or libc code and contains no GPL code.

## open-field license (MIT)

Copyright (c) 2026 open-field contributors

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
