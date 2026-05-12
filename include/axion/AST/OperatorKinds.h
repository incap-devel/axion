




#pragma once

namespace axion {

enum class BinaryOp {
    ADD, SUB, MUL, DIV, MOD,
    EQ, NEQ, LT, GT, LTE, GTE,
    BIT_AND, BIT_OR, BIT_XOR,
    SHL, SHR,
    LOGICAL_AND, LOGICAL_OR,
    PIPE
};

enum class UnaryOp {
    NEG, NOT, BIT_NOT, LOGICAL_NOT, DEREF, ADDR
};

}
