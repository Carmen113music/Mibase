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

# 1.147: MibaseSeparadorRoformer — BS-RoFormer SW (6 instruments) amb la targeta gràfica (Vulkan). El motor és a extern/bsroformer
# (MIT) i ggml (MIT) es baixa amb una versió fixa. Cal el Vulkan SDK per compilar-lo; per fer-lo anar, només el controlador de la targeta.
option(MIBASE_ROFORMER "Compila el separador BS-RoFormer" OFF)
option(MIBASE_ROFORMER_VULKAN "El separador BS-RoFormer amb Vulkan (la targeta gràfica)" ON)
if(MIBASE_ROFORMER)
    set(GGML_VULKAN ${MIBASE_ROFORMER_VULKAN} CACHE BOOL "" FORCE)
    set(GGML_NATIVE OFF CACHE BOOL "" FORCE)    # que no depengui del processador de la màquina que compila
    set(GGML_OPENMP OFF CACHE BOOL "" FORCE)
    set(GGML_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GGML_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(MIBASE_COMPARTIDES ${BUILD_SHARED_LIBS})
    set(BUILD_SHARED_LIBS OFF)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    FetchContent_Declare(ggml
        GIT_REPOSITORY https://github.com/ggml-org/ggml.git
        GIT_TAG        v0.15.3
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(ggml)
    set(BUILD_SHARED_LIBS ${MIBASE_COMPARTIDES})
    set(ROFORMER ${CMAKE_SOURCE_DIR}/extern/bsroformer)
    add_executable(MibaseSeparadorRoformer MibaseSeparadorRoformer.cpp
        ${ROFORMER}/src/model.cpp ${ROFORMER}/src/inference.cpp ${ROFORMER}/src/utils.cpp)
    target_include_directories(MibaseSeparadorRoformer PRIVATE ${ROFORMER}/include ${ROFORMER}/src)
    target_link_libraries(MibaseSeparadorRoformer PRIVATE ggml Threads::Threads)
    target_compile_features(MibaseSeparadorRoformer PRIVATE cxx_std_17)
    # Memòria que fa servir la xarxa, mesurada a la CI: una part fixa i una que creix amb els segons del tros
    target_compile_definitions(MibaseSeparadorRoformer PRIVATE MB_FIXOS=600.0 MB_PER_SEGON=250.0)
    if(WIN32)
        target_link_libraries(MibaseSeparadorRoformer PRIVATE shell32)
        target_compile_options(MibaseSeparadorRoformer PRIVATE /utf-8 /W0 /bigobj)
    else()
        target_compile_options(MibaseSeparadorRoformer PRIVATE -w)
    endif()
endif()
