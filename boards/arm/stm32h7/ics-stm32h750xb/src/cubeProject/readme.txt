
$tc = Join-Path $PWD "cmake/gcc-arm-none-eabi.cmake"
cmake -S . -B build_debug -G "Ninja" -DCMAKE_TOOLCHAIN_FILE="$tc" -DCMAKE_BUILD_TYPE=Debug
cmake --build build_debug
cmake --build build_debug --target clean


cmake -S . -B build_release -G "Ninja" -DCMAKE_TOOLCHAIN_FILE="$tc" -DCMAKE_BUILD_TYPE=Release
cmake --build build_release
cmake --build build_release --target clean