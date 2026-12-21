#include "valiant/ast/serializer.hpp"
#include "valiant/parser/parser.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    const std::string_view input(reinterpret_cast<const char*>(data), size);
    valiant::ast::File first;
    try {
        valiant::parser::Parser parser(input, "fuzz.cmake");
        first = parser.parse();
    } catch (const std::runtime_error&) {
        return 0;
    }

    const std::string serialized = valiant::ast::Serializer::serialize(first);
    valiant::parser::Parser reparser(serialized, "fuzz.cmake");
    const valiant::ast::File second = reparser.parse();
    assert(first.commands.size() == second.commands.size());
    for (std::size_t i = 0; i < first.commands.size(); ++i) {
        assert(first.commands[i].name == second.commands[i].name);
        assert(first.commands[i].is_quoted_name == second.commands[i].is_quoted_name);
        assert(first.commands[i].args.size() == second.commands[i].args.size());
        for (std::size_t j = 0; j < first.commands[i].args.size(); ++j) {
            assert(first.commands[i].args[j].kind() == second.commands[i].args[j].kind());
            assert(first.commands[i].args[j].text() == second.commands[i].args[j].text());
        }
    }
    return 0;
}
