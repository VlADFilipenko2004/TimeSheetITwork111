#pragma once
#include "Models.h"
#include <vector>
#include <string>


namespace DataHandler {
    // файлы данных
    inline const char* USERS_FILE = "users.txt";
    inline const char* EMPLOYEES_FILE = "employees.txt";
    inline const char* PROJECTS_FILE = "projects.txt";
    inline const char* TASKS_FILE = "tasks.txt";
    inline const char* ENTRIES_FILE = "time_entries.txt";

    // загрузка
    std::vector<User>      loadUsers(const std::string& path = USERS_FILE);
    std::vector<Employee>  loadEmployees(const std::string& path = EMPLOYEES_FILE);
    std::vector<Project>   loadProjects(const std::string& path = PROJECTS_FILE);
    std::vector<Task>      loadTasks(const std::string& path = TASKS_FILE);
    std::vector<TimeEntry> loadEntries(const std::string& path = ENTRIES_FILE);

    // сохранение
    void saveUsers(const std::string& path, const std::vector<User>& v);
    void saveEmployees(const std::string& path, const std::vector<Employee>& v);
    void saveProjects(const std::string& path, const std::vector<Project>& v);
    void saveTasks(const std::string& path, const std::vector<Task>& v);
    void saveEntries(const std::string& path, const std::vector<TimeEntry>& v);
}
