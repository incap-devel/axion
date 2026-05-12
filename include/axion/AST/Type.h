
#pragma once

#include <cstddef>
#include <memory>
#include <string>

namespace axion {

struct Type {
    enum Kind {
        I32, I64, F32, F64, BOOL, VOID,
        POINTER, ARRAY, STRUCT,
        U8, U16, U32, U64, I8, I16
    } kind;

    std::unique_ptr<Type> pointee;
    std::unique_ptr<Type> elementType;
    std::size_t arraySize;
    std::string structName;

    explicit Type(Kind k) : kind(k), arraySize(0) {}
    Type(Kind k, std::unique_ptr<Type> p) : kind(k), pointee(std::move(p)), arraySize(0) {}
    Type(Kind k, std::unique_ptr<Type> elem, std::size_t size)
        : kind(k), elementType(std::move(elem)), arraySize(size) {}
    Type(Kind k, std::string name) : kind(k), arraySize(0), structName(std::move(name)) {}

    bool isUnsigned() const {
        return kind == U8 || kind == U16 || kind == U32 || kind == U64;
    }
    bool isSigned() const {
        return kind == I8 || kind == I16 || kind == I32 || kind == I64;
    }
};

}
