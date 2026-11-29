# Cross-compile the 32-bit Windows parts (game DLL, proxy, launcher, Windows server)
# from Linux with llvm-mingw: https://github.com/mstorsjo/llvm-mingw
# Usage: cmake -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DLLVM_MINGW=/path/to/llvm-mingw
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)

if(NOT LLVM_MINGW)
    set(LLVM_MINGW $ENV{LLVM_MINGW})
endif()
if(LLVM_MINGW)
    set(_bin "${LLVM_MINGW}/bin/")
endif()

set(CMAKE_C_COMPILER   ${_bin}i686-w64-mingw32-clang)
set(CMAKE_CXX_COMPILER ${_bin}i686-w64-mingw32-clang++)
set(CMAKE_RC_COMPILER  ${_bin}i686-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
