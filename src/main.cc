#include <fstream>
#include <iomanip>
#include <iostream>

#include "interpret.h"
#include "lex.h"
#include "parse.h"
#include "typecheck.h"

std::string read_file(const std::string &path) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  std::string buf(f.tellg(), '\0');
  f.seekg(0);
  f.read(buf.data(), buf.size());
  return buf;
}

int main(int argc, char *argv[]) {
  if (argc < 2) {
    std::cerr << "expected input file" << std::endl;
    return 1;
  }

  const char *filename = argv[1];

  std::string src = read_file(filename);

  lang::Lexer lexer(src);
  lang::parse::Parser parser(lexer);
  auto prog = parser.parse();
  if (prog.ok()) {
    for (auto &func : prog.value().functions) {
      lang::print(std::cout, func);
      std::cout << std::endl;
    }
  } else {
    lang::print(std::cerr, prog.error(), src);
    std::cerr << std::endl;
    return 1;
  }
  lang::typecheck::TypeChecker tyck;
  auto tyck_result = tyck.check_program(prog.value());
  if (!tyck_result.ok()) {
    lang::print(std::cerr, tyck_result.error(), src);
    std::cerr << std::endl;
    return 1;
  }
  lang::interpret::Interpreter interp(prog.value());
  auto result = interp.eval_call("main", {});
  if (result.ok()) {
    std::cout << "main returned: "
              << std::get<lang::interpret::IntValue>(result.value()->v).value
              << std::endl;
  } else {
    lang::print(std::cerr, result.error(), src);
    std::cerr << std::endl;
    return 1;
  }

  return 0;
}