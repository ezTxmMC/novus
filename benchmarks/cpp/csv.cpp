#include <cstdint>
#include <iostream>
#include <string>
#include <unordered_map>

int main() {
    std::string doc;
    doc.reserve(100000 * 16);
    for (int i = 0; i < 100000; i++) {
        if (i) doc.push_back('\n');
        doc += "dept_";
        doc += std::to_string(i % 20);
        doc.push_back(',');
        doc += std::to_string((i * 37) % 500);
        doc.push_back(',');
        doc += std::to_string(i % 5);
    }
    std::unordered_map<std::string, int64_t> totals;
    int64_t grand = 0;
    size_t pos = 0;
    while (pos < doc.size()) {
        size_t nl = doc.find('\n', pos);
        if (nl == std::string::npos) nl = doc.size();
        size_t c1 = doc.find(',', pos);
        size_t c2 = doc.find(',', c1 + 1);
        std::string dept = doc.substr(pos, c1 - pos);
        int64_t a = std::stoll(doc.substr(c1 + 1, c2 - c1 - 1));
        int64_t b = std::stoll(doc.substr(c2 + 1, nl - c2 - 1));
        int64_t val = a * (b + 1);
        totals[dept] += val;
        grand += val;
        pos = nl + 1;
    }
    std::cout << totals.size() << " " << totals["dept_0"] << " " << grand << "\n";
    return 0;
}
