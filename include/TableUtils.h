#ifndef TABLEUTILS_H
#define TABLEUTILS_H

#include <iostream>
#include <vector>
#include <string>

#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

namespace tbl {
    enum class Align { Left, Right };

    struct Col {
        std::string header;
        Align align = Align::Left;
    };

    int  dispWidth(const std::string& s);             // ширина для консоли
    const char* sym(bool unicode, const char* ascii, const char* utf8);
    std::string rep(const std::string& s, size_t n);

    std::vector<size_t> widths(const std::vector<Col>& cols,
        const std::vector<std::vector<std::string>>& rows);

    std::string pad(const std::string& s, size_t w, Align a);

    void drawSepTop(const std::vector<size_t>& w, bool uni);
    void drawSepMid(const std::vector<size_t>& w, bool uni);
    void drawSepBot(const std::vector<size_t>& w, bool uni);

    void printRow(const std::vector<std::string>& cells,
        const std::vector<size_t>& w,
        const std::vector<Col>& cols,
        bool uni);

    void printTable(const std::vector<Col>& cols,
        const std::vector<std::vector<std::string>>& rows,
        bool unicode = true);
}

#endif
