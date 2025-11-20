#pragma once
#include "Models.h"
#include <vector>
#include <string>

class TimeSheetApp {
public:
    void mainMenu();

private:
    // Текущий пользователь/контекст
    User currentUser{};
    int  currentUserId{ -1 };
    int  currentEmployeeId{ -1 };
    std::string currentRole; // "admin" / "user"

    // Данные в памяти
    std::vector<User>      users;
    std::vector<Employee>  employees;
    std::vector<Project>   projects;
    std::vector<Task>      tasks;
    std::vector<TimeEntry> entries;

    // ===== low-level утилиты =====
    static void        clearLine();
    static std::string fakeHash(const std::string& s);
    static std::string nowDate();         // YYYY-MM-DD
    static std::string nowDateTime();     // YYYY-MM-DD HH:MM
    static double      hoursBetween(const std::string& fromDT, const std::string& toDT);
    static std::string askStr(const std::string& prompt);
    static int         askInt(const std::string& prompt);
    static double      askDouble(const std::string& prompt);

    template <class T, class F>
    static int nextId(const std::vector<T>& v, F getId) {
        int mx = 0; for (const auto& x : v) mx = std::max(mx, getId(x)); return mx + 1;
    }

    // ===== загрузка/сохранение =====
    void loadAll();
    void saveAll();

    // ===== auth =====
    bool authenticate(const std::string& login, const std::string& pass);

    // ===== уровни меню =====
    void adminMenu();
    void userMenu();

    // ===== Просмотр =====
    void viewEmployees() const;
    void viewProjects() const;
    void viewTasks() const;
    void viewEntriesPaged(int pageSize = 20) const;
    void viewMyTasks() const;
    void viewMyEntriesPaged(int pageSize = 20) const;

    // ===== Добавление =====
    void addEmployee();
    void addProject();
    void addTask();
    void addEntry();

    // ===== Редактирование (по id) =====
    void editEmployee();
    void editProject();
    void editTask();
    void editEntry();

    // ===== Удаление =====
    void deleteEmployee();   // мягко: active=false
    void deleteProject();    // мягко: active=false
    void deleteTask();       // жёстко
    void deleteEntry();      // жёстко

    // ===== Поиск/фильтрация =====
    void searchEmployees();
    void searchProjects();
    void searchTasks();
    void searchEntries();

    // ===== Сортировки =====
    void sortEmployees();
    void sortProjects();
    void sortTasks();
    void sortEntries();

    // ===== Пользователи =====
    void addUser();
    void editUser();
    void deleteUser();
    void resetPassword();

    // ===== Инд. задание: расчёт ЗП =====
    void salaryReport();

    // ===== Быстрые действия пользователя =====
    void quickClockIn();
    void quickClockOut();
    void addEntryManual();

    // Табель текущего пользователя
    void myTimesheetForPeriod();
};
