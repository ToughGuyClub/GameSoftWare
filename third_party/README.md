# Bundled dependencies

The bundled GLFW library sources and generated GLEW sources are compiled locally. No network, package manager,
prebuilt GLFW/GLEW DLL, or absolute developer-machine path is required at build time.

- GLFW 3.4: https://github.com/glfw/glfw/releases/tag/3.4
  Source: https://codeload.github.com/glfw/glfw/zip/refs/tags/3.4
  License: glfw-3.4/LICENSE.md (zlib/libpng)
- GLEW 2.1.0: https://github.com/nigels-com/glew/releases/tag/glew-2.1.0
  Source: https://github.com/nigels-com/glew/releases/download/glew-2.1.0/glew-2.1.0.zip
  License: glew-2.1.0/LICENSE.txt
  The existing Dependencies/glew.h is byte-identical to this version's GL/glew.h.
- Nanum Gothic Regular: https://github.com/google/fonts/tree/main/ofl/nanumgothic
  Included under BaseProject_SE/SimpleGame/Assets/Fonts with OFL.txt.
  Loaded privately only when Malgun Gothic is absent; no system font installation.

The bundle omits the GLEW generator, standalone utilities and build systems, and the
GLFW examples, tests, documentation and their support files. The root CMake project
disables those GLFW targets. SHA256.json covers the retained upstream files and font.

Downloaded 2026-11-04. Upstream source files have not been modified.
Archive SHA-256 (archives are not needed for building):

- `glfw-3.4.zip`: `a133ddc3d3c66143eba9035621db8e0bcf34dba1ee9514a9e23e96afd39fd57a`
- `glew-2.1.0.zip`: `2700383d4de2455f06114fbaf872684f15529d4bdc5cdea69b5fb0e9aa7763f1`
