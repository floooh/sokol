# LLM maintained.
setup_emsdk() {
    if [ ! -d "build/emsdk" ] ; then
        mkdir -p build && cd build
        git clone https://github.com/emscripten-core/emsdk.git
        cd emsdk
        ./emsdk install latest
        ./emsdk activate latest
        cd ../..
    fi
    source build/emsdk/emsdk_env.sh
}

# The Android presets use the NDK in ANDROID_NDK_HOME (the GitHub runner sets it).
setup_android() {
    if [ ! -f "${ANDROID_NDK_HOME:-}/build/cmake/android.toolchain.cmake" ] ; then
        echo "error: set ANDROID_NDK_HOME to an Android NDK directory" >&2
        exit 1
    fi
}

build() {
    gen_preset=$1
    build_preset=$2
    cmake --preset $gen_preset
    cmake --build --preset $build_preset
}

analyze() {
    cfg=$1
    backend=$2
    mode=$3
    mkdir -p build/$cfg && cd build/$cfg
    cmake -GNinja -DSOKOL_BACKEND=$backend -DCMAKE_BUILD_TYPE=$mode -DUSE_ANALYZER=ON -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ ../..
    cmake --build .
    cd ../..
}

runtest() {
    cfg=$1
    binary=${2:-sokol-test}
    echo "==============================================================="
    echo "=== RUNNING: $binary [$cfg]"
    echo "==============================================================="
    cd build/$cfg
    ./$binary
    cd ../..
}
