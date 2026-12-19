// SPDX-License-Identifier: GPL-2.0-only
// Run with the path to a text file containing "test123" as its first word.
#include <cwchar>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct Base { virtual ~Base() = default; };
struct Derived : Base {};
static std::string message = "global construction";

__attribute__((noinline)) static bool derived(Base *p) {
    return dynamic_cast<Derived *>(p) != nullptr;
}

__attribute__((noinline)) static void fail() {
    throw std::runtime_error(message);
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    Base a;
    Derived b;
    if (derived(&a) || !derived(&b)) return 2;
    std::map<std::string, int> m;
    m[message] = 42;
    std::vector<std::string> v{message};
    if (v.at(0) != "global construction" || m[v[0]] != 42) return 3;

    std::ostringstream out;
    out << 3.14f;
    if (out.str() != "3.14") return 4;
    std::ifstream in(argv[1]);
    std::string value;
    if (!(in >> value) || value != "test123") return 5;

    wchar_t formatted[16];
    if (swprintf(formatted, 16, L"%.2f", 3.14) != 4 || wcscmp(formatted, L"3.14"))
        return 6;
    std::wstringstream wide;
    wide << L"number " << 42;
    if (wide.str() != L"number 42") return 7;

    try {
        fail();
    } catch (const std::exception &e) {
        if (message != e.what()) return 8;
        std::cout << "GNU C++ runtime passed" << std::endl;
        return 0;
    }
    return 9;
}
