add_library(axionBasic STATIC
    Diagnostic.cpp
)

target_include_directories(axionBasic PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)
