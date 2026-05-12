add_executable(axion
    Main.cpp
)

target_include_directories(axion PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(axion PRIVATE
    axionBasic
    axionLex
    axionParse
    axionCodeGen
    ${LLVM_LIBS}
    ${LLVM_SYSTEM_LIBS}
)

target_link_options(axion PRIVATE ${LLVM_LDFLAGS})
