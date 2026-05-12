add_library(axionParse STATIC
    Parser.cpp
)

target_include_directories(axionParse PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(axionParse PUBLIC axionLex)
