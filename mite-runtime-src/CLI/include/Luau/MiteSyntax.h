// Mite syntax extension for Luau: expands class/struct declarations into
// plain Luau before parsing. This file is part of the Mite fork of Luau.
#pragma once

#include <string>

namespace Mite
{
    std::string applySyntax(const std::string& source);
}
