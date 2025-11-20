#include "Models.h"
#include <sstream>
#include <vector>
#include <cctype>
#include <cstdlib>
#include <iomanip> // <— нужно для std::fixed и std::setprecision

// ---------- utils (ИСПРАВЛЕННАЯ ВЕРСИЯ) ----------

// Явная проверка на ASCII-пробелы, чтобы isspace()
// с локалью .UTF-8 не "съедала" кириллицу.
static auto is_ascii_ws = [](unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
    };

static void ltrim(std::string& s) {
    while (!s.empty() && is_ascii_ws((unsigned char)s.front())) s.erase(s.begin());
}
static void rtrim(std::string& s) {
    while (!s.empty() && is_ascii_ws((unsigned char)s.back())) s.pop_back();
}
static void trim(std::string& s) {
    ltrim(s);
    rtrim(s);
}
static void strip_semi(std::string& s) {
    for (char& c : s) if (c == ';') c = ' ';
}

// ----------------------------------------------------


static std::string join(const std::vector<std::string>& v, char sep = ';') {
    std::ostringstream os; for (size_t i = 0; i < v.size(); ++i) { if (i) os << sep; os << v[i]; } return os.str();
}
static std::vector<std::string> split(const std::string& s, char sep = ';') {
    std::vector<std::string> r; std::string cur;
    for (char c : s) { if (c == sep) { r.push_back(cur); cur.clear(); } else cur += c; }
    r.push_back(cur);
    for (auto& x : r) trim(x); // Теперь здесь используется ИСПРАВЛЕННЫЙ trim
    return r;
}
static bool is_number_str(const std::string& s) {
    if (s.empty()) return false;
    char* end = nullptr; std::strtod(s.c_str(), &end);
    return end && *end == '\0';
}
static bool is_bool_str(const std::string& s) {
    return s == "0" || s == "1" || s == "true" || s == "false" || s == "TRUE" || s == "FALSE";
}

// форматирование чисел (исключаем rvalue-стримы)
static std::string fmt6(double v) {
    std::ostringstream os; os << std::fixed << std::setprecision(6) << v; return os.str();
}
static std::string fmt2(double v) {
    std::ostringstream os; os << std::fixed << std::setprecision(2) << v; return os.str();
}

// ---------- User ----------
std::string User::toString() const {
    return join({ std::to_string(id), login, password_hash, role,
                  std::to_string(employee_id), isLocked ? "1" : "0" });
}
User User::fromString(const std::string& line) {
    auto t = split(line); User u{};
    if (t.size() >= 6) {
        u.id = std::stoi(t[0]); u.login = t[1]; u.password_hash = t[2]; u.role = t[3];
        u.employee_id = std::stoi(t[4]); u.isLocked = (t[5] == "1" || t[5] == "true" || t[5] == "TRUE");
    }
    return u;
}

// ---------- Employee (понимает старый и новый порядок) ----------
std::string Employee::toString() const {
    // Единый порядок: id;fullName;department;position;hourlyRate;active
    return join({ std::to_string(id), fullName, department, position, fmt6(hourlyRate), active ? "1" : "0" });
}
Employee Employee::fromString(const std::string& line) {
    auto t = split(line); Employee e{};
    if (t.size() < 6) return e;

    // Старый: id;fullName;hourlyRate;active;department;position
    // Новый:  id;fullName;department;position;hourlyRate;active
    bool legacy = is_number_str(t[2]) && is_bool_str(t[3]);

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
    strip_semi(e.fullName); strip_semi(e.department); strip_semi(e.position);
    return e;
}

// ---------- Project ----------
std::string Project::toString() const {
    return join({ std::to_string(id), code, name, customer, active ? "1" : "0" });
}
Project Project::fromString(const std::string& line) {
    auto t = split(line); Project p{};
    if (t.size() >= 5) {
        p.id = std::stoi(t[0]); p.code = t[1]; p.name = t[2]; p.customer = t[3];
        p.active = (t[4] == "1" || t[4] == "true" || t[4] == "TRUE");
    }
    strip_semi(p.code); strip_semi(p.name); strip_semi(p.customer);
    return p;
}

// ---------- Task ----------
std::string Task::toString() const {
    return join({ std::to_string(id), std::to_string(projectId), code, title, status, std::to_string(priority) });
}
Task Task::fromString(const std::string& line) {
    auto t = split(line); Task x{};
    if (t.size() >= 6) {
        x.id = std::stoi(t[0]); x.projectId = std::stoi(t[1]); x.code = t[2];
        x.title = t[3]; x.status = t[4]; x.priority = std::stoi(t[5]);
    }
    strip_semi(x.code); strip_semi(x.title); strip_semi(x.status);
    return x;
}

// ---------- TimeEntry (8 или 10 полей) ----------
std::string TimeEntry::toString() const {
    return join({ std::to_string(id), std::to_string(employeeId), std::to_string(projectId), std::to_string(taskId),
                  date, fmt2(hours), type, comment, startTs, endTs });
}
TimeEntry TimeEntry::fromString(const std::string& line) {
    auto t = split(line); TimeEntry e{};
    if (t.size() >= 8) {
        e.id = std::stoi(t[0]); e.employeeId = std::stoi(t[1]); e.projectId = std::stoi(t[2]); e.taskId = std::stoi(t[3]);
        e.date = t[4]; e.hours = std::stod(t[5]); e.type = t[6]; e.comment = t[7];
        if (t.size() >= 10) { e.startTs = t[8]; e.endTs = t[9]; }
    }
    strip_semi(e.type); strip_semi(e.comment);
    return e;
}