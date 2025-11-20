#include "DataHandler.h"
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cstdlib>

// ===== служебные =====
static void strip_utf8_bom(std::string& s) {
    if (s.size() >= 3 &&
        (unsigned char)s[0] == 0xEF &&
        (unsigned char)s[1] == 0xBB &&
        (unsigned char)s[2] == 0xBF) {
        s.erase(0, 3);
    }
}
static void trim_ascii_ws(std::string& s) {
    auto isws = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; };
    while (!s.empty() && isws((unsigned char)s.front())) s.erase(s.begin());
    while (!s.empty() && isws((unsigned char)s.back()))  s.pop_back();
}
static std::vector<std::string> split_sc(const std::string& s) {
    std::vector<std::string> r; std::string cur;
    for (char c : s) { if (c == ';') { r.push_back(cur); cur.clear(); } else cur += c; }
    r.push_back(cur);
    for (auto& x : r) trim_ascii_ws(x);
    return r;
}
static bool looks_bool01(const std::string& s) {
    return s == "0" || s == "1" || s == "true" || s == "false" || s == "TRUE" || s == "FALSE";
}
static bool looks_number(const std::string& s) {
    if (s.empty()) return false;
    char* end = nullptr; std::strtod(s.c_str(), &end);
    return end && *end == '\0';
}

// ===== generic load/save c BOM =====
template <class T, class FromFn>
static std::vector<T> loadGeneric(const std::string& path, FromFn from) {
    std::vector<T> v;
    std::ifstream f(path, std::ios::binary);
    if (!f) return v;
    std::string line; bool first = true;
    while (std::getline(f, line)) {
        if (first) { strip_utf8_bom(line); first = false; }
        if (!line.empty()) v.push_back(from(line));
    }
    return v;
}
template <class T, class ToFn>
static void saveGeneric(const std::string& path, const std::vector<T>& v, ToFn to) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    static const unsigned char bom[3] = { 0xEF,0xBB,0xBF };
    f.write(reinterpret_cast<const char*>(bom), 3);
    for (const auto& x : v) {
        std::string row = to(x);
        f.write(row.data(), static_cast<std::streamsize>(row.size()));
        f.put('\n');
    }
}

// ===== загрузка =====
std::vector<User> DataHandler::loadUsers(const std::string& path) {
    return loadGeneric<User>(path, User::fromString);
}

// Специализированный, «жёсткий» загрузчик сотрудников:
// — съедает BOM;
// — пропускает битые строки (включая содержащие U+FFFD «�»);
// — понимает и старый, и новый порядок полей.
std::vector<Employee> DataHandler::loadEmployees(const std::string& path) {
    std::vector<Employee> v;
    std::ifstream f(path, std::ios::binary);
    if (!f) return v;
    std::string line; bool first = true;

    while (std::getline(f, line)) {
        if (first) { strip_utf8_bom(line); first = false; }
        if (line.empty()) continue;

        // Если уже лежит U+FFFD (�) — строка безвозвратно испорчена
        if (line.find("\xEF\xBF\xBD") != std::string::npos) continue;

        auto t = split_sc(line);
        if (t.size() < 6) continue;

        bool legacy = looks_number(t[2]) && looks_bool01(t[3]);
        if (legacy) {
            if (!looks_number(t[0]) || !looks_number(t[2]) || !looks_bool01(t[3])) continue;
        }
        else {
            if (!looks_number(t[0]) || !looks_number(t[4]) || !looks_bool01(t[5])) continue;
        }

        Employee e{};
        e.id = std::stoi(t[0]);
        e.fullName = t[1];

        if (legacy) {
            e.hourlyRate = std::stod(t[2]);
            e.active = (t[3] == "1" || t[3] == "true" || t[3] == "TRUE");
            e.department = t[4];
            e.position = t[5];
        }
        else {
            e.department = t[2];
            e.position = t[3];
            e.hourlyRate = std::stod(t[4]);
            e.active = (t[5] == "1" || t[5] == "true" || t[5] == "TRUE");
        }

        for (char& c : e.fullName)   if (c == ';') c = ' ';
        for (char& c : e.department) if (c == ';') c = ' ';
        for (char& c : e.position)   if (c == ';') c = ' ';

        if (e.id > 0) v.push_back(e);
    }
    return v;
}

std::vector<Project> DataHandler::loadProjects(const std::string& path) {
    return loadGeneric<Project>(path, Project::fromString);
}
std::vector<Task> DataHandler::loadTasks(const std::string& path) {
    return loadGeneric<Task>(path, Task::fromString);
}
std::vector<TimeEntry> DataHandler::loadEntries(const std::string& path) {
    return loadGeneric<TimeEntry>(path, TimeEntry::fromString);
}

// ===== сохранение =====
void DataHandler::saveUsers(const std::string& path, const std::vector<User>& v) {
    saveGeneric<User>(path, v, [](const User& x) { return x.toString(); });
}
void DataHandler::saveEmployees(const std::string& path, const std::vector<Employee>& v) {
    saveGeneric<Employee>(path, v, [](const Employee& x) { return x.toString(); });
}
void DataHandler::saveProjects(const std::string& path, const std::vector<Project>& v) {
    saveGeneric<Project>(path, v, [](const Project& x) { return x.toString(); });
}
void DataHandler::saveTasks(const std::string& path, const std::vector<Task>& v) {
    saveGeneric<Task>(path, v, [](const Task& x) { return x.toString(); });
}
void DataHandler::saveEntries(const std::string& path, const std::vector<TimeEntry>& v) {
    saveGeneric<TimeEntry>(path, v, [](const TimeEntry& x) { return x.toString(); });
}
