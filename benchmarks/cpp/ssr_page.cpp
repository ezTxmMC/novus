#include <iostream>
#include <string>

static void append_escaped(std::string& out, const std::string& s) {
    for (char c : s) {
        switch (c) {
            case '&': out.append("&amp;"); break;
            case '<': out.append("&lt;"); break;
            case '>': out.append("&gt;"); break;
            case '"': out.append("&quot;"); break;
            case '\'': out.append("&#39;"); break;
            default: out.push_back(c); break;
        }
    }
}

int main() {
    std::string doc;
    doc.reserve(3500000);
    doc.append("<!doctype html><html><head><title>Dashboard</title></head><body><table><tbody>");
    int active = 0;
    for (int i = 0; i < 25000; i++) {
        bool isOn = (i % 3 != 0);
        const char* badge = isOn ? "online" : "idle";
        const char* cls = isOn ? "row active" : "row idle";
        if (isOn) active++;
        std::string name = "Node #" + std::to_string(i) + (i % 5 == 0 ? " <prod & \"eu\">" : " worker");
        int score = (i * 17 + 23) % 1000;
        doc.append("<tr class=\"");
        doc.append(cls);
        doc.append("\" data-id=\"");
        doc.append(std::to_string(i));
        doc.append("\"><td>");
        append_escaped(doc, name);
        doc.append("</td><td><span class=\"badge\">");
        doc.append(badge);
        doc.append("</span></td><td>");
        doc.append(std::to_string(score));
        doc.append("</td></tr>");
    }
    doc.append("</tbody><tfoot><tr><td colspan=\"3\">Active: ");
    doc.append(std::to_string(active));
    doc.append("</td></tr></tfoot></table></body></html>");
    std::cout << doc.size() << ' ' << active << '\n';
}
