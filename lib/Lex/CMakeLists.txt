add_library(axionLex STATIC
    Lexer.cpp
    Preprocessor.cpp
)

target_include_directories(axionLex PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(axionLex PUBLIC axionBasic)
