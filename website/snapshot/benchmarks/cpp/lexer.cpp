#include <cstdint>
#include <iostream>
#include <string>

int main() {
    const std::string block =
        "let value_0 = (alpha + 12345) * 67 - \"hello world\";\n"
        "if (count >= 42 && ready != false) { total = total + 1; }\n"
        "return compute(item_9, \"text_literal\", 98765);\n"
        "// comment line with words 12345\n";
    std::string src;
    src.reserve(block.size() * 25000);
    for (int r = 0; r < 25000; r++) {
        src.append(block);
    }
    size_t n = src.size();
    size_t i = 0;
    int64_t ids = 0, nums = 0, strs = 0, ops = 0;
    while (i < n) {
        unsigned char c = static_cast<unsigned char>(src[i]);
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            i++;
        } else if (c == '/' && i + 1 < n && src[i + 1] == '/') {
            i += 2;
            while (i < n && src[i] != '\n') i++;
        } else if (c == '"') {
            i++;
            while (i < n && src[i] != '"') i++;
            if (i < n) i++;
            strs++;
        } else if (c >= '0' && c <= '9') {
            i++;
            while (i < n && src[i] >= '0' && src[i] <= '9') i++;
            nums++;
        } else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_') {
            i++;
            while (i < n) {
                unsigned char d = static_cast<unsigned char>(src[i]);
                if ((d >= 'A' && d <= 'Z') || (d >= 'a' && d <= 'z') || (d >= '0' && d <= '9') || d == '_') i++;
                else break;
            }
            ids++;
        } else {
            ops++;
            i++;
        }
    }
    std::cout << ids << ' ' << nums << ' ' << strs << ' ' << ops << '\n';
}
