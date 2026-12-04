add_executable(proves_motor proves_motor.cpp)
target_link_libraries(proves_motor PRIVATE mibase_motor)

if(MSVC)
    target_compile_options(proves_motor PRIVATE /utf-8)
endif()

add_test(NAME proves_motor COMMAND proves_motor)

# 1.52: els pesos de la xarxa de bateria, per a les proves
target_compile_definitions(proves_motor PRIVATE MIBASE_PESOS_ADTOF="${CMAKE_SOURCE_DIR}/motor/dades/adtof_bateria.bin" MIBASE_PESOS_AMBIENT="${CMAKE_SOURCE_DIR}/motor/dades/essentia_ambient.bin")
