# 1.34: MibaseSeparador — Demucs v4 (demucs.cpp de Sevag Hanssian, MIT, a extern/demucs) + Eigen 3.4 (MPL 2.0, només capçaleres).
include(FetchContent)

# Eigen: el del sistema si n'hi ha (Linux), si no una versió fixa (3.4.0).
find_package(Eigen3 3.4 QUIET NO_MODULE)
if(NOT TARGET Eigen3::Eigen)
    FetchContent_Declare(eigen
        URL      https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_GetProperties(eigen)
    if(NOT eigen_POPULATED)
        FetchContent_Populate(eigen)
    endif()
    add_library(eigen_capcaleres INTERFACE)
    target_include_directories(eigen_capcaleres SYSTEM INTERFACE ${eigen_SOURCE_DIR})
    add_library(Eigen3::Eigen ALIAS eigen_capcaleres)
endif()

set(DEMUCS ${CMAKE_SOURCE_DIR}/extern/demucs/src)
add_executable(MibaseSeparador
    MibaseSeparador.cpp
    ${DEMUCS}/crosstransformer.cpp
    ${DEMUCS}/dsp.cpp
    ${DEMUCS}/encdec.cpp
    ${DEMUCS}/layers.cpp
    ${DEMUCS}/lstm.cpp
    ${DEMUCS}/model_apply.cpp
    ${DEMUCS}/model_inference.cpp
    ${DEMUCS}/model_load.cpp)
target_include_directories(MibaseSeparador PRIVATE ${DEMUCS})
target_link_libraries(MibaseSeparador PRIVATE Eigen3::Eigen)
target_compile_features(MibaseSeparador PRIVATE cxx_std_17)
# Índexs d'Eigen de 32 bits: demucs.cpp fa servir Eigen::array<int, N>, i a Windows, si no coincideixen, no compila.
# Els tensors més grans (6 fonts × 2 canals × 20 minuts) caben de sobres en un int.
target_compile_definitions(MibaseSeparador PRIVATE NDEBUG EIGEN_DONT_PARALLELIZE EIGEN_DEFAULT_DENSE_INDEX_TYPE=int)
if(WIN32)
    target_link_libraries(MibaseSeparador PRIVATE shell32)
endif()
find_package(Threads REQUIRED)
target_link_libraries(MibaseSeparador PRIVATE Threads::Threads)
if(MSVC)
    # AVX2: Eigen va molt més ràpid (ordinadors de 2013 cap endavant).
    target_compile_options(MibaseSeparador PRIVATE /O2 /bigobj /arch:AVX2 /fp:fast /utf-8 /W0)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i.86" AND NOT CMAKE_OSX_ARCHITECTURES MATCHES "arm64")
    target_compile_options(MibaseSeparador PRIVATE -O3 -mavx2 -mfma -ffast-math -fno-finite-math-only -w)
else()
    # 1.95: Mac amb xip Apple (M1…M4) i altres ARM: sense AVX (Eigen hi fa servir NEON tot sol).
    target_compile_options(MibaseSeparador PRIVATE -O3 -ffast-math -fno-finite-math-only -w)
endif()

# 1.37: MibaseSeparadorGPU — el mateix programa amb ONNX Runtime + DirectML (la targeta gràfica). Només a Windows: la
# CI hi posa el paquet NuGet a MIBASE_ORT_DIR (Microsoft.ML.OnnxRuntime.DirectML, MIT) i va amb onnxruntime.dll i
# DirectML.dll al costat. És un programa a part perquè, si alguna cosa d'ONNX Runtime falla, el normal continuï anant.
set(MIBASE_ORT_DIR "" CACHE PATH "Carpeta del paquet Microsoft.ML.OnnxRuntime.DirectML (desempaquetat)")
if(WIN32 AND MIBASE_ORT_DIR)
    add_executable(MibaseSeparadorGPU
        MibaseSeparador.cpp
        ${DEMUCS}/crosstransformer.cpp
        ${DEMUCS}/dsp.cpp
        ${DEMUCS}/encdec.cpp
        ${DEMUCS}/layers.cpp
        ${DEMUCS}/lstm.cpp
        ${DEMUCS}/model_apply.cpp
        ${DEMUCS}/model_inference.cpp
        ${DEMUCS}/model_load.cpp)
    target_include_directories(MibaseSeparadorGPU PRIVATE ${DEMUCS} ${MIBASE_ORT_DIR}/build/native/include)
    target_link_libraries(MibaseSeparadorGPU PRIVATE Eigen3::Eigen Threads::Threads shell32 dxgi
                          ${MIBASE_ORT_DIR}/runtimes/win-x64/native/onnxruntime.lib)
    target_compile_features(MibaseSeparadorGPU PRIVATE cxx_std_17)
    target_compile_definitions(MibaseSeparadorGPU PRIVATE NDEBUG EIGEN_DONT_PARALLELIZE EIGEN_DEFAULT_DENSE_INDEX_TYPE=int MIBASE_ORT)
    target_compile_options(MibaseSeparadorGPU PRIVATE /O2 /bigobj /arch:AVX2 /fp:fast /utf-8 /W0)
    message(STATUS "MibaseSeparadorGPU amb ONNX Runtime + DirectML: ${MIBASE_ORT_DIR}")
endif()
