add_library(axionCodeGen STATIC
    CodeGenerator.cpp
)

target_include_directories(axionCodeGen PUBLIC
    ${PROJECT_SOURCE_DIR}/include
    ${LLVM_INCLUDE_DIRS}
)

target_compile_definitions(axionCodeGen PUBLIC ${LLVM_DEFINITIONS_LIST})

target_link_libraries(axionCodeGen
    PUBLIC  axionBasic
    PRIVATE ${LLVM_LIBS} ${LLVM_SYSTEM_LIBS}
)
