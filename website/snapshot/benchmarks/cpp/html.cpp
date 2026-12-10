#include <iostream>
#include <string>

static void append_escaped(std::string &out, const std::string &s) {
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out.push_back(c); break;
        }
    }
}

int main() {
    std::string doc;
    doc.reserve(50000 * 80);
    for (int i = 0; i < 50000; i++) {
        std::string title = (i % 4 == 0)
            ? ("Item #" + std::to_string(i) + " <tag & \"quote\" 'single'>")
            : ("Item #" + std::to_string(i) + " plain text");
        doc += "<article data-id=\"";
        doc += std::to_string(i);
        doc += "\"><h2>";
        append_escaped(doc, title);
        doc += "</h2></article>";
    }
    std::cout << doc.size() << "\n";
    return 0;
}
