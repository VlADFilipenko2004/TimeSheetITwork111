#include "TableUtils.h"
#include <vector>
#include <string>
#include <algorithm>
#include <sstream>
#include <locale>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

namespace tbl {

    // --- Ширина строки для консоли ---------------------------------------------
    // На Windows: конвертируем UTF-8 -> UTF-16 и считаем количество wchar_t.
    // Этого достаточно для кириллицы/ASCII и рамок.
    int dispWidth(const std::string& s) {
        // считаем количество UTF-8 кодпоинтов (байты начала символов)
        int count = 0;
        for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++count;
        return count;
    }


    const char* sym(bool unicode, const char* ascii, const char* utf8) {
        return unicode ? utf8 : ascii;
    }

    std::string rep(const std::string& s, size_t n) {
        std::string r; r.reserve(s.size() * n);
        for (size_t i = 0; i < n; ++i) r += s;
        return r;
    }

    std::vector<size_t> widths(const std::vector<Col>& cols,
        const std::vector<std::vector<std::string>>& rows) {
        std::vector<size_t> w(cols.size(), 0);
        for (size_t i = 0; i < cols.size(); ++i)
            w[i] = std::max(w[i], (size_t)dispWidth(cols[i].header));

        for (const auto& r : rows)
            for (size_t i = 0; i < cols.size(); ++i)
                if (i < r.size()) w[i] = std::max(w[i], (size_t)dispWidth(r[i]));

        for (auto& x : w) x += 2; // по пробелу с двух сторон
        return w;
    }

    std::string pad(const std::string& s, size_t w, Align a) {
        int width = dispWidth(s);
        if ((size_t)width >= w) return s;
        size_t spaces = w - (size_t)width;
        if (a == Align::Left)  return s + std::string(spaces, ' ');
        else                   return std::string(spaces, ' ') + s;
    }

    void drawSepTop(const std::vector<size_t>& w, bool uni) {
        std::string h = sym(uni, "-", u8"─");
        std::string tl = sym(uni, "+", u8"┌");
        std::string tm = sym(uni, "+", u8"┬");
        std::string tr = sym(uni, "+", u8"┐");

        std::cout << tl;
        for (size_t i = 0; i < w.size(); ++i) {
            std::cout << rep(h, w[i]);
            std::cout << (i + 1 == w.size() ? tr : tm);
        }
        std::cout << "\n";
    }

    void drawSepMid(const std::vector<size_t>& w, bool uni) {
        std::string h = sym(uni, "-", u8"─");
        std::string ml = sym(uni, "+", u8"├");
        std::string mm = sym(uni, "+", u8"┼");
        std::string mr = sym(uni, "+", u8"┤");

        std::cout << ml;
        for (size_t i = 0; i < w.size(); ++i) {
            std::cout << rep(h, w[i]);
            std::cout << (i + 1 == w.size() ? mr : mm);
        }
        std::cout << "\n";
    }

    void drawSepBot(const std::vector<size_t>& w, bool uni) {
        std::string h = sym(uni, "-", u8"─");
        std::string bl = sym(uni, "+", u8"└");
        std::string bm = sym(uni, "+", u8"┴");
        std::string br = sym(uni, "+", u8"┘");

        std::cout << bl;
        for (size_t i = 0; i < w.size(); ++i) {
            std::cout << rep(h, w[i]);
            std::cout << (i + 1 == w.size() ? br : bm);
        }
        std::cout << "\n";
    }

    void printRow(const std::vector<std::string>& cells,
        const std::vector<size_t>& w,
        const std::vector<Col>& cols,
        bool uni) {
        std::string v = sym(uni, "|", u8"│");
        std::cout << v;
        for (size_t i = 0; i < w.size(); ++i) {
            std::string cell = (i < cells.size()) ? cells[i] : "";
            std::string inner = pad(cell, w[i] - 2, cols[i].align);
            std::cout << " " << inner << " " << v;
        }
        std::cout << "\n";
    }

    void printTable(const std::vector<Col>& cols,
        const std::vector<std::vector<std::string>>& rows,
        bool unicode) {
        auto w = widths(cols, rows);

        drawSepTop(w, unicode);

        std::vector<std::string> head;
        head.reserve(cols.size());
        for (auto& c : cols) head.push_back(c.header);
        printRow(head, w, cols, unicode);

        drawSepMid(w, unicode);
        for (auto& r : rows) printRow(r, w, cols, unicode);
        drawSepBot(w, unicode);
    }

} // namespace tbl
