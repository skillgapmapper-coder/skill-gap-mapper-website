#pragma once
// Shared types and small helpers used across the whole project.
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// One proficiency scale for both syllabus topics and job-role requirements.
enum class Level { None = 0, Awareness = 1, Working = 2, Proficient = 3 };

inline int lv(Level l) { return static_cast<int>(l); }
inline Level toLevel(int v) { return static_cast<Level>(std::max(0, std::min(3, v))); }
inline const char* levelName(Level l) {
    switch (l) {
        case Level::Awareness:  return "Awareness";
        case Level::Working:    return "Working";
        case Level::Proficient: return "Proficient";
        default:                return "None";
    }
}

using Profile = std::map<std::string, Level>;  // skill -> level held

inline Level levelOf(const Profile& p, const std::string& skill) {
    auto it = p.find(skill);
    return it == p.end() ? Level::None : it->second;
}

inline std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    size_t a = s.find_first_not_of(ws);
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(ws) - a + 1);
}
inline std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
// Keeps empty fields (including a trailing one), unlike a getline loop.
inline std::vector<std::string> split(const std::string& s, char d) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == d) { out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    out.push_back(cur);
    return out;
}
inline std::string fmt(double v, int precision = 1) {
    double scale = std::pow(10.0, precision);
    v = std::round(v * scale) / scale;
    if (v == 0) v = 0;  // avoids printing "-0.0"
    std::ostringstream o;
    o << std::fixed << std::setprecision(precision) << v;
    return o.str();
}

// Generic ranking template: used for both colleges and students.
template <typename T, typename KeyFn>
std::vector<T> rankDesc(std::vector<T> v, KeyFn key) {
    std::stable_sort(v.begin(), v.end(),
                     [&](const T& a, const T& b) { return key(a) > key(b); });
    return v;
}
