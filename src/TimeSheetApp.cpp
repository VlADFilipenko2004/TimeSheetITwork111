#include "TimeSheetApp.h"
#include "TableUtils.h"
#include "DataHandler.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <limits>
#include <cctype>
#include <ctime>


#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#endif

using tbl::Align;
using tbl::Col;

// ===== безопасный ввод / утилиты строк =====
static void trim_all(std::string& s) {
    auto isws = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
        };
    while (!s.empty() && isws((unsigned char)s.front())) s.erase(s.begin());
    while (!s.empty() && isws((unsigned char)s.back()))  s.pop_back();
    for (char& c : s) if (c == ';' || c == '\t' || c == '\r') c = ' ';
}

#ifdef _WIN32
static std::string w2u(const std::wstring& ws) {
    if (ws.empty()) return {};
    int need = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
    std::string out(need, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), out.data(), need, nullptr, nullptr);
    return out;
}
#endif

static std::string readLine(const std::string& prompt) {
    std::cout << prompt;
#ifdef _WIN32
    // Если запускаемся в обычной консоли/окне отладки VS – читаем как UTF-16
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    DWORD fileType = GetFileType(hIn);
    bool isConsole = (fileType == FILE_TYPE_CHAR);
    if (isConsole) {
        // читаем до перевода строки
        std::wstring ws;
        ws.reserve(256);
        for (;;) {
            wchar_t buf[256];
            DWORD read = 0;
            if (!ReadConsoleW(hIn, buf, 255, &read, nullptr) || read == 0) break;
            // обрезаем \r\n в конце
            for (DWORD i = 0; i < read; ++i) {
                if (buf[i] == L'\r' || buf[i] == L'\n') {
                    ws.append(buf, buf + i);
                    // «дочитали» лишнее? оставим в буфере консоли — ок
                    read = 0;
                    break;
                }
            }
            if (read) { ws.append(buf, buf + read); continue; }
            break;
        }
        std::string s = w2u(ws);
        trim_all(s);
        return s;
    }
#endif
    // если ввод перенаправлен из файла/pipe — обычный getline в UTF-8
    std::string s;
    std::getline(std::cin, s);
    trim_all(s);
    return s;
}



static std::string readLineNonEmpty(const std::string& prompt) {
    for (;;) {
        std::string s = readLine(prompt);
        if (!s.empty()) return s;
        std::cout << "Поле не может быть пустым. Повторите ввод.\n";
    }
}


static int readIntLn(const std::string& prompt, int def = 0) {
    while (true) {
        std::string s = readLine(prompt);
        if (s.empty()) return def;
        try { return std::stoi(s); }
        catch (...) { std::cout << "Неверное число.\n"; }
    }
}
static double readDoubleLn(const std::string& prompt, double def = 0.0) {
    while (true) {
        std::string s = readLine(prompt);
        for (char& c : s) if (c == ',') c = '.';
        if (s.empty()) return def;
        try { return std::stod(s); }
        catch (...) { std::cout << "Неверное число.\n"; }
    }
}

// обёртки для совместимости с остальным кодом
static int    readInt(const std::string& prompt) { return readIntLn(prompt, 0); }
static int    readInt(const std::string& prompt, int def) { return readIntLn(prompt, def); }
static double readDouble(const std::string& prompt) { return readDoubleLn(prompt, 0.0); }
static double readDouble(const std::string& prompt, double def) { return readDoubleLn(prompt, def); }

static std::string readLineDef(const std::string& prompt, const std::string& def) {
    std::cout << prompt << " [" << def << "]: ";
    std::string s = readLine("");          // наша wide-safe версия, НЕ std::getline
    return s.empty() ? def : s;
}
static int readIntDefLn(const std::string& prompt, int def) {
    std::cout << prompt << " [" << def << "]: ";
    std::string s = readLine("");          // читаем строкой → парсим
    if (s.empty()) return def;
    try { return std::stoi(s); }
    catch (...) { return def; }
}

static double readDoubleDefLn(const std::string& prompt, double def) {
    std::cout << prompt << " [" << def << "]: ";
    std::string s = readLine("");          // читаем строкой → парсим
    for (char& c : s) if (c == ',') c = '.';
    if (s.empty()) return def;
    try { return std::stod(s); }
    catch (...) { return def; }
}
// короткая обёртка под используемое имя
static double readDoubleDef(const std::string& prompt, double def) {
    return readDoubleDefLn(prompt, def);
}

// ========= low-level =========
void TimeSheetApp::clearLine() { std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n'); }
std::string TimeSheetApp::fakeHash(const std::string& s) { return "H:" + s; }

static std::tm tmFrom(const std::string& ymd, bool withTime) {
    std::tm t{}; t.tm_isdst = -1;
    if (withTime) {
        int Y, M, D, h, m;
        if (std::sscanf(ymd.c_str(), "%d-%d-%d %d:%d", &Y, &M, &D, &h, &m) == 5) {
            t.tm_year = Y - 1900; t.tm_mon = M - 1; t.tm_mday = D; t.tm_hour = h; t.tm_min = m; t.tm_sec = 0;
        }
    }
    else {
        int Y, M, D;
        if (std::sscanf(ymd.c_str(), "%d-%d-%d", &Y, &M, &D) == 3) {
            t.tm_year = Y - 1900; t.tm_mon = M - 1; t.tm_mday = D; t.tm_hour = 0; t.tm_min = 0; t.tm_sec = 0;
        }
    }
    return t;
}
std::string TimeSheetApp::nowDate() {
    std::time_t tt = std::time(nullptr); std::tm tm{}; localtime_s(&tm, &tt);
    char buf[16]; std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return buf;
}
std::string TimeSheetApp::nowDateTime() {
    std::time_t tt = std::time(nullptr); std::tm tm{}; localtime_s(&tm, &tt);
    char buf[22]; std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
        tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min);
    return buf;
}
double TimeSheetApp::hoursBetween(const std::string& fromDT, const std::string& toDT) {
    std::tm a = tmFrom(fromDT, true), b = tmFrom(toDT, true);
    std::time_t ta = std::mktime(&a), tb = std::mktime(&b);
    if (ta == -1 || tb == -1) return 0.0;
    return std::difftime(tb, ta) / 3600.0;
}
std::string TimeSheetApp::askStr(const std::string& prompt) { return readLine(prompt); }
int         TimeSheetApp::askInt(const std::string& prompt) { return readInt(prompt); }
double      TimeSheetApp::askDouble(const std::string& prompt) { return readDouble(prompt); }

// ========= load/save =========
static void ensureDefaultAdmin(std::vector<User>& users) {
    if (!users.empty()) return;
    User u; u.id = 1; u.login = "admin"; u.password_hash = "H:admin123"; u.role = "admin"; u.employee_id = -1; u.isLocked = false;
    users.push_back(u);
}

void TimeSheetApp::loadAll() {
#ifdef _WIN32
    SetConsoleOutputCP(65001); // печатаем UTF-8
#endif
    users = DataHandler::loadUsers();
    ensureDefaultAdmin(users);
    employees = DataHandler::loadEmployees();
    projects = DataHandler::loadProjects();
    tasks = DataHandler::loadTasks();
    entries = DataHandler::loadEntries();
}


void TimeSheetApp::saveAll() {
    DataHandler::saveUsers(DataHandler::USERS_FILE, users);
    DataHandler::saveEmployees(DataHandler::EMPLOYEES_FILE, employees);
    DataHandler::saveProjects(DataHandler::PROJECTS_FILE, projects);
    DataHandler::saveTasks(DataHandler::TASKS_FILE, tasks);
    DataHandler::saveEntries(DataHandler::ENTRIES_FILE, entries);
}

// ========= auth =========
bool TimeSheetApp::authenticate(const std::string& login, const std::string& pass) {
    const std::string hashed = fakeHash(pass);
    for (const auto& u : users) {
        if (u.login == login && (u.password_hash == pass || u.password_hash == hashed) && !u.isLocked) {
            currentUser = u; currentUserId = u.id; currentEmployeeId = u.employee_id; currentRole = u.role;
            return true;
        }
    }
    return false;
}

// ========= main loop =========
void TimeSheetApp::mainMenu() {
    loadAll();
    while (true) {
        std::cout << "\n=== TimeSheetIT ===\n"
            << "1. Вход (админ)\n2. Вход (пользователь)\n0. Выход\nВыбор: ";
        int ch; if (!(std::cin >> ch)) { std::cin.clear(); clearLine(); continue; }
        clearLine();
        if (ch == 0) { saveAll(); std::cout << "Пока!\n"; return; }

        std::string login = askStr("Логин: ");
        std::string pass = askStr("Пароль: ");

        if (!authenticate(login, pass)) { std::cout << "Ошибка входа.\n"; continue; }
        if (currentRole == "admin") adminMenu(); else userMenu();
    }
}

// ========= admin menu =========
void TimeSheetApp::adminMenu() {
    while (true) {
        std::cout << "\n=== Админ-меню ===\n"
            << "1. Просмотр: сотрудники\n"
            << "2. Просмотр: проекты\n"
            << "3. Просмотр: задачи\n"
            << "4. Просмотр: учёт времени (постранично)\n"
            << "5. Добавить сотрудника\n"
            << "6. Добавить проект\n"
            << "7. Добавить задачу\n"
            << "8. Добавить запись времени\n"
            << "9. Редактировать (сотр/прож/задача/время)\n"
            << "10. Удалить (сотр/прож/задача/время)\n"
            << "11. Поиск/фильтр (быстрые)\n"
            << "12. Сортировки (быстрые)\n"
            << "13. Отчёт по зарплате (период)\n"
            << "14. Управление пользователями\n"
            << "0. В главное меню\nВыбор: ";
        int ch; if (!(std::cin >> ch)) { std::cin.clear(); clearLine(); continue; }
        clearLine();
        if (ch == 0) { saveAll(); return; }

        switch (ch) {
        case 1: viewEmployees(); break;
        case 2: viewProjects(); break;
        case 3: viewTasks(); break;
        case 4: viewEntriesPaged(); break;
        case 5: addEmployee(); break;
        case 6: addProject(); break;
        case 7: addTask(); break;
        case 8: addEntry(); break;
        case 9: {
            std::cout << "1-сотр,2-проект,3-задача,4-время: ";
            int t; if (!(std::cin >> t)) { std::cin.clear(); clearLine(); break; } clearLine();
            if (t == 1) editEmployee();
            else if (t == 2) editProject();
            else if (t == 3) editTask();
            else if (t == 4) editEntry();
            break;
        }
        case 10: {
            std::cout << "1-сотр(soft),2-проект(soft),3-задача(hard),4-время(hard): ";
            int t; if (!(std::cin >> t)) { std::cin.clear(); clearLine(); break; } clearLine();
            if (t == 1) deleteEmployee();
            else if (t == 2) deleteProject();
            else if (t == 3) deleteTask();
            else if (t == 4) deleteEntry();
            break;
        }
        case 11: {
            std::cout << "1-сотр,2-проекты,3-задачи,4-время: ";
            int t; if (!(std::cin >> t)) { std::cin.clear(); clearLine(); break; } clearLine();
            if (t == 1) searchEmployees();
            else if (t == 2) searchProjects();
            else if (t == 3) searchTasks();
            else if (t == 4) searchEntries();
            break;
        }
        case 12: {
            std::cout << "1-сотр,2-проекты,3-задачи,4-время: ";
            int t; if (!(std::cin >> t)) { std::cin.clear(); clearLine(); break; } clearLine();
            if (t == 1) sortEmployees();
            else if (t == 2) sortProjects();
            else if (t == 3) sortTasks();
            else if (t == 4) sortEntries();
            break;
        }
        case 13: salaryReport(); break;
        case 14: {
            std::cout << "1-добавить,2-изменить,3-удалить,4-сброс пароля: ";
            int t; if (!(std::cin >> t)) { std::cin.clear(); clearLine(); break; } clearLine();
            if (t == 1) addUser();
            else if (t == 2) editUser();
            else if (t == 3) deleteUser();
            else if (t == 4) resetPassword();
            break;
        }
        default: std::cout << "Неверный пункт.\n";
        }
    }
}

// ========= user menu =========
void TimeSheetApp::userMenu() {
    while (true) {
        std::cout << "\n=== Меню пользователя ===\n"
            << "1. Мои задачи\n"
            << "2. Мои записи времени (постранично)\n"
            << "3. Быстро: начало (clock-in)\n"
            << "4. Быстро: окончание (clock-out)\n"
            << "5. Добавить запись вручную\n"
            << "6. Мой табель за период\n"
            << "0. В главное меню\nВыбор: ";
        int ch; if (!(std::cin >> ch)) { std::cin.clear(); clearLine(); continue; }
        clearLine();
        if (ch == 0) { saveAll(); return; }
        switch (ch) {
        case 1: viewMyTasks(); break;
        case 2: viewMyEntriesPaged(); break;
        case 3: quickClockIn(); break;
        case 4: quickClockOut(); break;
        case 5: addEntryManual(); break;
        case 6: myTimesheetForPeriod(); break;
        default: std::cout << "Неверный пункт.\n";
        }
    }
}

// ========= Views =========
void TimeSheetApp::viewEmployees() const {
    std::vector<Col> cols = {
        {"id",Align::Right},{"ФИО",Align::Left},{"Отдел",Align::Left},
        {"Должность",Align::Left},{"Ставка",Align::Right},{"Активен",Align::Left}
    };
    std::vector<std::vector<std::string>> rows;
    for (const auto& e : employees) {
        rows.push_back({ std::to_string(e.id), e.fullName, e.department, e.position,
                         (std::ostringstream() << std::fixed << std::setprecision(6) << e.hourlyRate).str(),
                         e.active ? "да" : "нет" });
    }
    tbl::printTable(cols, rows, true);
}
void TimeSheetApp::viewProjects() const {
    std::vector<Col> cols = {
        {"id",Align::Right},{"Код",Align::Left},{"Название",Align::Left},{"Заказчик",Align::Left},{"Активен",Align::Left}
    };
    std::vector<std::vector<std::string>> rows;
    for (const auto& p : projects)
        rows.push_back({ std::to_string(p.id), p.code, p.name, p.customer, p.active ? "да" : "нет" });
    tbl::printTable(cols, rows, true);
}
void TimeSheetApp::viewTasks() const {
    std::vector<Col> cols = {
        {"id",Align::Right},{"Проект",Align::Right},{"Код",Align::Left},{"Задача",Align::Left},{"Статус",Align::Left},{"Приор",Align::Right}
    };
    std::vector<std::vector<std::string>> rows;
    for (const auto& t : tasks)
        rows.push_back({ std::to_string(t.id), std::to_string(t.projectId), t.code, t.title, t.status, std::to_string(t.priority) });
    tbl::printTable(cols, rows, true);
}
void TimeSheetApp::viewEntriesPaged(int pageSize) const {
    if (entries.empty()) { std::cout << "Записей нет.\n"; return; }
    int total = (int)entries.size(), page = 0;
    while (true) {
        int L = page * pageSize, R = std::min(L + pageSize, total);
        std::vector<Col> cols = {
            {"id",Align::Right},{"Emp",Align::Right},{"Prj",Align::Right},{"Task",Align::Right},
            {"Дата",Align::Left},{"Часы",Align::Right},{"Тип",Align::Left},{"Комментарий",Align::Left}
        };
        std::vector<std::vector<std::string>> rows;
        for (int i = L; i < R; ++i) {
            const auto& e = entries[i];
            rows.push_back({ std::to_string(e.id),std::to_string(e.employeeId),std::to_string(e.projectId),
                             std::to_string(e.taskId), e.date,
                             (std::ostringstream() << std::fixed << std::setprecision(2) << e.hours).str(),
                             e.type, e.comment });
        }
        std::cout << "\nСтраница " << (page + 1) << " из " << ((total + pageSize - 1) / pageSize) << "\n";
        tbl::printTable(cols, rows, true);
        std::cout << "n-next, p-prev, q-quit: ";
        char c; std::cin >> c; clearLine();
        if (c == 'q') break; if (c == 'n' && R < total) ++page; if (c == 'p' && page > 0) --page;
    }
}
void TimeSheetApp::viewMyTasks() const {
    std::vector<Col> cols = { {"id",Align::Right},{"Проект",Align::Right},{"Код",Align::Left},{"Задача",Align::Left},{"Статус",Align::Left} };
    std::vector<std::vector<std::string>> rows;
    for (const auto& t : tasks)
        rows.push_back({ std::to_string(t.id), std::to_string(t.projectId), t.code, t.title, t.status });
    tbl::printTable(cols, rows, true);
}
void TimeSheetApp::viewMyEntriesPaged(int pageSize) const {
    std::vector<TimeEntry> mine;
    for (const auto& e : entries) if (e.employeeId == currentEmployeeId) mine.push_back(e);
    if (mine.empty()) { std::cout << "Ваших записей нет.\n"; return; }
    int total = (int)mine.size(), page = 0;
    while (true) {
        int L = page * pageSize, R = std::min(L + pageSize, total);
        std::vector<Col> cols = { {"id",Align::Right},{"Дата",Align::Left},{"Проект",Align::Right},{"Задача",Align::Right},{"Часы",Align::Right},{"Тип",Align::Left} };
        std::vector<std::vector<std::string>> rows;
        for (int i = L; i < R; ++i) {
            const auto& e = mine[i];
            rows.push_back({ std::to_string(e.id),e.date,std::to_string(e.projectId),std::to_string(e.taskId),
                             (std::ostringstream() << std::fixed << std::setprecision(2) << e.hours).str(), e.type });
        }
        std::cout << "\nСтраница " << (page + 1) << " из " << ((total + pageSize - 1) / pageSize) << "\n";
        tbl::printTable(cols, rows, true);
        std::cout << "n-next, p-prev, q-quit: ";
        char c; std::cin >> c; clearLine();
        if (c == 'q') break; if (c == 'n' && R < total) ++page; if (c == 'p' && page > 0) --page;
    }
}

// ========= Add =========
void TimeSheetApp::addEmployee() {
    Employee e;
    e.id = nextId(employees, [](const Employee& x) { return x.id; });
    e.fullName = readLineNonEmpty("ФИО: ");
    e.department = readLineNonEmpty("Отдел: ");
    e.position = readLineNonEmpty("Должность: ");
    e.hourlyRate = readDoubleLn("Ставка (руб/час): ");
    e.active = true;
    employees.push_back(e);
    saveAll();
    std::cout << "OK\n";
}

void TimeSheetApp::addProject() {
    Project p;
    p.id = nextId(projects, [](const Project& x) { return x.id; });
    p.code = readLine("Код: ");
    p.name = readLine("Название: ");
    p.customer = readLine("Заказчик: ");
    p.active = true;
    projects.push_back(p); saveAll(); std::cout << "OK\n";
}
void TimeSheetApp::addTask() {
    Task t;
    t.id = nextId(tasks, [](const Task& x) { return x.id; });
    t.projectId = readInt("projectId: ");
    t.code = readLine("Код: ");
    t.title = readLine("Задача: ");
    t.status = "open";
    t.priority = 0;
    tasks.push_back(t); saveAll(); std::cout << "OK\n";
}
void TimeSheetApp::addEntry() {
    TimeEntry e;
    e.id = nextId(entries, [](const TimeEntry& x) { return x.id; });
    e.employeeId = readInt("employeeId: ");
    e.projectId = readInt("projectId: ");
    e.taskId = readInt("taskId: ");
    e.date = readLine("Дата (YYYY-MM-DD): ");
    e.hours = readDouble("Часы: ");
    e.type = readLine("Тип (regular/overtime): ");
    e.comment = readLine("Комментарий: ");
    entries.push_back(e); saveAll(); std::cout << "OK\n";
}

// ========= Edit =========
template <class T, class F>
static T* findById(std::vector<T>& v, F getId, int id) {
    for (auto& x : v) if (getId(x) == id) return &x; return nullptr;
}

void TimeSheetApp::editEmployee() {
    const int id = readInt("id сотрудника: ");
    auto it = std::find_if(employees.begin(), employees.end(), [&](const Employee& x) { return x.id == id; });
    if (it == employees.end()) { std::cout << "Сотрудник не найден.\n"; return; }

    Employee& e = *it;

    std::cout << "Текущие данные:\n"
        << "ФИО: " << e.fullName
        << ", Отдел: " << e.department
        << ", Должность: " << e.position
        << ", Ставка: " << e.hourlyRate
        << ", Активен: " << (e.active ? "да" : "нет") << "\n";

    e.fullName = readLineDef("ФИО", e.fullName);
    e.department = readLineDef("Отдел", e.department);
    e.position = readLineDef("Должность", e.position);
    e.hourlyRate = readDoubleDefLn("Ставка", e.hourlyRate);
    e.active = readIntDefLn("Активен (1/0)", e.active ? 1 : 0) != 0;

    saveAll(); std::cout << "Сохранено.\n";
}
void TimeSheetApp::editProject() {
    int id = readInt("id проекта: ");
    if (auto* p = findById(projects, [](const Project& x) { return x.id; }, id)) {
        p->code = readLine("Код: ");
        p->name = readLine("Название: ");
        p->customer = readLine("Заказчик: ");
        p->active = readInt("Активен (1/0): ", p->active ? 1 : 0) != 0;
        saveAll(); std::cout << "OK\n";
    }
    else std::cout << "Не найдено.\n";
}
void TimeSheetApp::editTask() {
    int id = readInt("id задачи: ");
    if (auto* t = findById(tasks, [](const Task& x) { return x.id; }, id)) {
        t->projectId = readInt("projectId: ", t->projectId);
        t->code = readLineDef("Код", t->code);
        t->title = readLineDef("Задача", t->title);
        t->status = readLineDef("Статус", t->status);
        t->priority = readInt("Приоритет: ", t->priority);
        saveAll(); std::cout << "OK\n";
    }
    else std::cout << "Не найдено.\n";
}
void TimeSheetApp::editEntry() {
    int id = readInt("id записи времени: ");
    if (auto* e = findById(entries, [](const TimeEntry& x) { return x.id; }, id)) {
        e->employeeId = readInt("employeeId: ", e->employeeId);
        e->projectId = readInt("projectId: ", e->projectId);
        e->taskId = readInt("taskId: ", e->taskId);
        e->date = readLineDef("Дата (YYYY-MM-DD)", e->date);
        e->hours = readDoubleDef("Часы", e->hours);
        e->type = readLineDef("Тип", e->type);
        e->comment = readLineDef("Комментарий", e->comment);
        saveAll(); std::cout << "OK\n";
    }
    else std::cout << "Не найдено.\n";
}

// ========= Delete =========
void TimeSheetApp::deleteEmployee() {
    int id = readInt("id сотрудника: ");
    if (auto* e = findById(employees, [](const Employee& x) { return x.id; }, id)) {
        e->active = false; saveAll(); std::cout << "Помечен как неактивный.\n";
    }
    else std::cout << "Не найдено.\n";
}
void TimeSheetApp::deleteProject() {
    int id = readInt("id проекта: ");
    if (auto* p = findById(projects, [](const Project& x) { return x.id; }, id)) {
        p->active = false; saveAll(); std::cout << "Помечен как неактивный.\n";
    }
    else std::cout << "Не найдено.\n";
}
void TimeSheetApp::deleteTask() {
    int id = readInt("id задачи: ");
    auto it = std::remove_if(tasks.begin(), tasks.end(), [=](const Task& t) { return t.id == id; });
    if (it != tasks.end()) { tasks.erase(it, tasks.end()); saveAll(); std::cout << "Удалено.\n"; }
    else std::cout << "Не найдено.\n";
}
void TimeSheetApp::deleteEntry() {
    int id = readInt("id записи времени: ");
    auto it = std::remove_if(entries.begin(), entries.end(), [=](const TimeEntry& e) { return e.id == id; });
    if (it != entries.end()) { entries.erase(it, entries.end()); saveAll(); std::cout << "Удалено.\n"; }
    else std::cout << "Не найдено.\n";
}

// ========= Search & Sort =========
void TimeSheetApp::searchEmployees() {
    std::string q = readLine("Поиск (ФИО/отдел/должность/active[0/1]): ");
    std::vector<Employee> res;
    for (const auto& e : employees) {
        std::string a = e.active ? "1" : "0";
        if (e.fullName.find(q) != std::string::npos || e.department.find(q) != std::string::npos ||
            e.position.find(q) != std::string::npos || a == q) res.push_back(e);
    }
    auto bak = employees; employees = res; viewEmployees(); employees = bak;
}
void TimeSheetApp::searchProjects() {
    std::string q = readLine("Поиск (код/название/заказчик/active[0/1]): ");
    std::vector<Project> res;
    for (const auto& p : projects) {
        std::string a = p.active ? "1" : "0";
        if (p.code.find(q) != std::string::npos || p.name.find(q) != std::string::npos ||
            p.customer.find(q) != std::string::npos || a == q) res.push_back(p);
    }
    auto bak = projects; projects = res; viewProjects(); projects = bak;
}
void TimeSheetApp::searchTasks() {
    std::string q = readLine("Поиск (код/статус/приоритет[число]/projectId[число]): ");
    std::vector<Task> res;
    for (const auto& t : tasks) {
        if (t.code.find(q) != std::string::npos || t.status.find(q) != std::string::npos ||
            std::to_string(t.priority) == q || std::to_string(t.projectId) == q) res.push_back(t);
    }
    auto bak = tasks; tasks = res; viewTasks(); tasks = bak;
}
void TimeSheetApp::searchEntries() {
    std::string q = readLine("Фильтр (empId/prjId/taskId/тип/дата YYYY-MM-DD): ");
    std::vector<TimeEntry> res;
    for (const auto& e : entries) {
        if (std::to_string(e.employeeId) == q || std::to_string(e.projectId) == q ||
            std::to_string(e.taskId) == q || e.type == q || e.date == q) res.push_back(e);
    }
    auto bak = entries; entries = res; viewEntriesPaged(); entries = bak;
}

void TimeSheetApp::sortEmployees() {
    std::cout << "По чём? 1-ФИО,2-ставка,3-отдел: ";
    int m; if (!(std::cin >> m)) { std::cin.clear(); clearLine(); return; } clearLine();
    auto v = employees;
    if (m == 1) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.fullName < b.fullName; });
    else if (m == 2) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.hourlyRate < b.hourlyRate; });
    else if (m == 3) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.department < b.department; });
    auto bak = employees; employees = v; viewEmployees(); employees = bak;
}
void TimeSheetApp::sortProjects() {
    std::cout << "1-код,2-название,3-активн: ";
    int m; if (!(std::cin >> m)) { std::cin.clear(); clearLine(); return; } clearLine();
    auto v = projects;
    if (m == 1) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.code < b.code; });
    else if (m == 2) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.name < b.name; });
    else if (m == 3) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.active > b.active; });
    auto bak = projects; projects = v; viewProjects(); projects = bak;
}
void TimeSheetApp::sortTasks() {
    std::cout << "1-проект,2-статус,3-приор,4-код: ";
    int m; if (!(std::cin >> m)) { std::cin.clear(); clearLine(); return; } clearLine();
    auto v = tasks;
    if (m == 1) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.projectId < b.projectId; });
    else if (m == 2) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.status < b.status; });
    else if (m == 3) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.priority < b.priority; });
    else if (m == 4) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.code < b.code; });
    auto bak = tasks; tasks = v; viewTasks(); tasks = bak;
}
void TimeSheetApp::sortEntries() {
    std::cout << "1-дата,2-сотр,3-проект,4-часы: ";
    int m; if (!(std::cin >> m)) { std::cin.clear(); clearLine(); return; } clearLine();
    auto v = entries;
    if (m == 1) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.date < b.date; });
    else if (m == 2) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.employeeId < b.employeeId; });
    else if (m == 3) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.projectId < b.projectId; });
    else if (m == 4) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.hours < b.hours; });
    auto bak = entries; entries = v; viewEntriesPaged(); entries = bak;
}

// ========= Salary =========
void TimeSheetApp::salaryReport() {
    std::string from = readLine("С даты (YYYY-MM-DD): ");
    std::string to = readLine("По дату включительно (YYYY-MM-DD): ");
    double overtimeK = readDouble("Коэфф. overtime (напр. 1.5): ", 1.5);

    struct Row { int empId; double reg{ 0 }, ot{ 0 }; };
    std::vector<Row> rows;
    auto get = [&](int empId)->Row& {
        for (auto& r : rows) if (r.empId == empId) return r;
        rows.push_back(Row{ empId }); return rows.back();
        };

    for (const auto& e : entries) {
        if (e.date < from || e.date > to) continue;
        auto& r = get(e.employeeId);
        if (e.type == "overtime") r.ot += e.hours; else r.reg += e.hours;
    }

    std::vector<Col> cols = { {"Emp",Align::Right},{"Обычн ч",Align::Right},{"Сверх ч",Align::Right},{"Ставка",Align::Right},{"Сумма",Align::Right} };
    std::vector<std::vector<std::string>> out;
    double total = 0.0;
    for (const auto& r : rows) {
        double rate = 0.0; for (const auto& emp : employees) if (emp.id == r.empId) { rate = emp.hourlyRate; break; }
        double sum = r.reg * rate + r.ot * rate * overtimeK; total += sum;
        out.push_back({ std::to_string(r.empId),
                        (std::ostringstream() << std::fixed << std::setprecision(2) << r.reg).str(),
                        (std::ostringstream() << std::fixed << std::setprecision(2) << r.ot).str(),
                        (std::ostringstream() << std::fixed << std::setprecision(2) << rate).str(),
                        (std::ostringstream() << std::fixed << std::setprecision(2) << sum).str() });
    }
    tbl::printTable(cols, out, true);
    std::cout << "ИТОГО по периоду: " << total << "\n";
}

// ========= Quick actions =========
void TimeSheetApp::quickClockIn() {
    TimeEntry e; e.id = nextId(entries, [](const TimeEntry& x) { return x.id; });
    e.employeeId = currentEmployeeId;
    e.projectId = readInt("projectId: ");
    e.taskId = readInt("taskId: ");
    e.date = nowDate(); e.hours = 0.0; e.type = "regular"; e.comment = "clock-in " + nowDateTime();
    entries.push_back(e); saveAll(); std::cout << "Начало зафиксировано (id " << e.id << ")\n";
}
void TimeSheetApp::quickClockOut() {
    for (int i = (int)entries.size() - 1; i >= 0; --i) {
        auto& x = entries[i];
        if (x.employeeId == currentEmployeeId && x.hours == 0.0) {
            x.hours = readDouble("Сколько часов поставить: ");
            x.comment = "clock-out " + nowDateTime(); saveAll(); std::cout << "Ок!\n"; return;
        }
    }
    std::cout << "Незакрытых записей не найдено.\n";
}
void TimeSheetApp::addEntryManual() { addEntry(); }

// ========= My timesheet =========
void TimeSheetApp::myTimesheetForPeriod() {
    std::string from = readLine("С даты (YYYY-MM-DD): ");
    std::string to = readLine("По дату включительно (YYYY-MM-DD): ");
    double reg = 0, ot = 0, cost = 0, rate = 0;
    for (const auto& emp : employees) if (emp.id == currentEmployeeId) { rate = emp.hourlyRate; break; }

    std::vector<Col> cols = { {"Дата",Align::Left},{"Проект",Align::Right},{"Задача",Align::Right},{"Часы",Align::Right},{"Тип",Align::Left} };
    std::vector<std::vector<std::string>> out;

    for (const auto& e : entries) {
        if (e.employeeId != currentEmployeeId) continue;
        if (e.date < from || e.date > to) continue;
        out.push_back({ e.date, std::to_string(e.projectId), std::to_string(e.taskId),
                        (std::ostringstream() << std::fixed << std::setprecision(2) << e.hours).str(), e.type });
        if (e.type == "overtime") ot += e.hours; else reg += e.hours;
    }
    tbl::printTable(cols, out, true);
    cost = reg * rate + ot * rate * 1.5;
    std::cout << "Итого часов: " << (reg + ot) << " (обычн=" << reg << ", овертайм=" << ot << ")  Стоимость~" << cost << "\n";
}

// ===== Пользователи =====
void TimeSheetApp::addUser() {
    User u;
    u.id = nextId(users, [](const User& x) { return x.id; });
    u.login = readLine("Логин: ");
    u.password_hash = fakeHash(readLine("Пароль: "));
    u.role = readLine("Роль (admin/user): ");
    u.employee_id = readInt("employee_id (или -1): ", -1);
    u.isLocked = false;
    users.push_back(u);
    saveAll();
    std::cout << "OK\n";
}

void TimeSheetApp::editUser() {
    int id = readInt("id пользователя: ", 0);
    if (auto* u = findById(users, [](const User& x) { return x.id; }, id)) {
        u->login = readLineDef("Логин", u->login);
        {
            std::string newPass = readLineDef("Новый пароль (Enter — без изменений)", "");
            if (!newPass.empty()) u->password_hash = fakeHash(newPass);
        }
        u->role = readLineDef("Роль (admin/user)", u->role);
        u->employee_id = readInt("employee_id (или -1): ", u->employee_id);
        u->isLocked = (readInt("Заблокировать? (1/0): ", u->isLocked ? 1 : 0) != 0);
        saveAll();
        std::cout << "OK\n";
    }
    else {
        std::cout << "Не найдено.\n";
    }
}

void TimeSheetApp::deleteUser() {
    int id = readInt("id пользователя: ", 0);
    auto it = std::remove_if(users.begin(), users.end(), [=](const User& u) { return u.id == id; });
    if (it != users.end()) {
        users.erase(it, users.end());
        saveAll();
        std::cout << "Удалён.\n";
    }
    else {
        std::cout << "Не найдено.\n";
    }
}

void TimeSheetApp::resetPassword() {
    int id = readInt("id пользователя: ", 0);
    if (auto* u = findById(users, [](const User& x) { return x.id; }, id)) {
        std::string p = readLine("Новый пароль: ");
        u->password_hash = fakeHash(p);
        saveAll();
        std::cout << "OK\n";
    }
    else {
        std::cout << "Не найдено.\n";
    }
}
