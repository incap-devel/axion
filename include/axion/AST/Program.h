
#pragma once

#include "axion/AST/Decl.h"

#include <memory>
#include <vector>

namespace axion {

struct Program {
    std::vector<std::unique_ptr<StructDecl>> structs;
    std::vector<std::unique_ptr<GlobalVarDecl>> globals;
    std::vector<std::unique_ptr<FunctionDecl>> functions;
};

}
