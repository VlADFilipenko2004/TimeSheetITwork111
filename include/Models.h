#pragma once
#include <string>
#include <vector>

struct User {
    int id{}; std::string login; std::string password_hash; std::string role;
    int employee_id{ -1 }; bool isLocked{ false };
    std::string toString() const;
    static User fromString(const std::string& line);
};

struct Employee {
    int id{}; std::string fullName, department, position;
    double hourlyRate{ 0.0 }; bool active{ true };
    std::string toString() const;
    static Employee fromString(const std::string& line);
};

struct Project {
    int id{}; std::string code, name, customer; bool active{ true };
    std::string toString() const;
    static Project fromString(const std::string& line);
};

struct Task {
    int id{}; int projectId{}; std::string code, title, status; int priority{ 0 };
    std::string toString() const;
    static Task fromString(const std::string& line);
};

// startTs / endTs — ISO "YYYY-MM-DD HH:MM". Если пусто — запись незакрыта.
struct TimeEntry {
    int id{}; int employeeId{}; int projectId{}; int taskId{};
    std::string date; double hours{ 0.0 }; std::string type; std::string comment;
    std::string startTs; std::string endTs;

    std::string toString() const;
    static TimeEntry fromString(const std::string& line); // понимает 8 и 10 полей
};
