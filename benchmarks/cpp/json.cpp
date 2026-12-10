#include <cctype>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

struct Record {
    int64_t id;
    std::string name;
    int64_t score;
    bool active;
};

static std::string serialize(const std::vector<Record> &items) {
    std::string out;
    out.reserve(items.size() * 64);
    out.push_back('[');
    for (size_t i = 0; i < items.size(); i++) {
        if (i) out.push_back(',');
        out += "{\"id\":";
        out += std::to_string(items[i].id);
        out += ",\"name\":\"";
        out += items[i].name;
        out += "\",\"score\":";
        out += std::to_string(items[i].score);
        out += ",\"active\":";
        out += items[i].active ? "true" : "false";
        out.push_back('}');
    }
    out.push_back(']');
    return out;
}

struct Parser {
    const std::string &s;
    size_t i = 0;
    void ws() { while (i < s.size() && std::isspace((unsigned char)s[i])) i++; }
    std::string str() {
        ws(); i++;
        size_t start = i;
        while (s[i] != '"') i++;
        std::string r = s.substr(start, i - start);
        i++;
        return r;
    }
    int64_t num() {
        ws();
        int64_t v = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') { v = v * 10 + (s[i] - '0'); i++; }
        return v;
    }
    bool boolean() {
        ws();
        if (s[i] == 't') { i += 4; return true; }
        i += 5; return false;
    }
    std::vector<Record> parse() {
        std::vector<Record> out;
        ws(); i++;
        while (true) {
            ws();
            if (s[i] == ']') { i++; break; }
            Record r{};
            i++; // '{'
            while (true) {
                std::string k = str();
                ws(); i++; // ':'
                if (k == "id") r.id = num();
                else if (k == "name") r.name = str();
                else if (k == "score") r.score = num();
                else if (k == "active") r.active = boolean();
                ws();
                if (s[i] == ',') { i++; continue; }
                i++; break; // '}'
            }
            out.push_back(std::move(r));
            ws();
            if (s[i] == ',') i++;
        }
        return out;
    }
};

int main() {
    std::vector<Record> items;
    items.reserve(20000);
    for (int i = 0; i < 20000; i++) {
        items.push_back({i, "user_" + std::to_string(i % 100), (i * 17) % 1000, i % 2 == 0});
    }
    std::string text = serialize(items);
    Parser p{text};
    auto parsed = p.parse();
    int64_t sum = 0;
    for (const auto &r : parsed) {
        if (r.active) sum += r.score;
    }
    std::cout << parsed.size() << " " << sum << "\n";
    return 0;
}
