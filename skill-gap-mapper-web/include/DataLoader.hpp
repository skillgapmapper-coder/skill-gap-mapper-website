#pragma once
// Reads the CSV files in the data directory into a World.
#include "Model.hpp"

class DataLoader {
public:
    // Skips blank lines and '#' comments; first real line is the header.
    static std::vector<std::vector<std::string>> readCsv(const std::string& path, size_t minCols) {
        std::ifstream f(path);
        if (!f) throw std::runtime_error("Cannot open " + path);
        std::vector<std::vector<std::string>> rows;
        std::string line;
        bool header = true;
        size_t lineNo = 0;
        while (std::getline(f, line)) {
            ++lineNo;
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;
            if (header) { header = false; continue; }
            auto cells = split(line, ',');
            for (auto& c : cells) c = trim(c);
            if (cells.size() < minCols)
                throw std::runtime_error(path + ":" + std::to_string(lineNo) + " expected at least " +
                                         std::to_string(minCols) + " columns");
            rows.push_back(cells);
        }
        return rows;
    }

    // "git:2;docker:1" -> {git: Working, docker: Awareness}; names go through alias normalisation.
    static Profile parseProfile(const std::string& s, const std::string& ctx) {
        Profile p;
        for (const auto& tok : split(s, ';')) {
            std::string t = trim(tok);
            if (t.empty()) continue;
            auto parts = split(t, ':');
            if (parts.size() != 2) throw std::runtime_error("Bad skill:level '" + t + "' in " + ctx);
            std::string skill = SkillRegistry::instance().normalize(parts[0]);
            warnIfUnknown(skill, ctx);
            Level l = toLevel(std::stoi(parts[1]));
            if (lv(l) > lv(levelOf(p, skill))) p[skill] = l;
        }
        return p;
    }

    static World load(const std::string& dir) {
        auto& reg = SkillRegistry::instance();
        reg.clear();
        World w;
        const std::string d = dir + "/";

        for (const auto& r : readCsv(d + "skills.csv", 2)) reg.addSkill(r[0], std::stod(r[1]));
        for (const auto& r : readCsv(d + "aliases.csv", 2)) reg.addAlias(r[0], r[1]);
        for (const auto& r : readCsv(d + "prereqs.csv", 2))
            w.graph.addEdge(reg.normalize(r[0]), reg.normalize(r[1]));

        for (const auto& r : readCsv(d + "roles.csv", 3)) {  // name,family,requirements
            std::map<std::string, Requirement> reqs;
            for (const auto& tok : split(r[2], ';')) {
                if (trim(tok).empty()) continue;
                auto p = split(tok, ':');  // skill:level:weight
                if (p.size() != 3) throw std::runtime_error("Bad requirement '" + tok + "' in roles.csv");
                std::string skill = reg.normalize(p[0]);
                warnIfUnknown(skill, "roles.csv");
                reqs[skill] = Requirement{toLevel(std::stoi(p[1])), std::stod(p[2])};
            }
            w.roles[lower(r[0])] = RoleFactory::create(lower(r[1]), r[0], reqs);
        }

        for (const auto& r : readCsv(d + "colleges.csv", 6)) {  // id,name,spf,lab,placement,rural
            College c;
            c.id = r[0]; c.name = r[1];
            c.studentsPerFaculty = std::stod(r[2]); c.labScore = std::stod(r[3]);
            c.placementRate = std::stod(r[4]);      c.rural = std::stod(r[5]);
            w.colleges[c.id] = c;
        }

        for (const auto& r : readCsv(d + "courses.csv", 5)) {  // college,code,title,type,topics
            auto it = w.colleges.find(r[0]);
            if (it == w.colleges.end()) throw std::runtime_error("courses.csv: unknown college " + r[0]);
            std::vector<Topic> topics;
            for (const auto& kv : parseProfile(r[4], "courses.csv:" + r[1])) topics.push_back(Topic{kv.first, kv.second});
            auto course = makeCourse(lower(r[3]), r[1], r[2], topics);
            it->second.courses.push_back(course);
            w.catalog[r[1]] = course;
            w.courseHome[r[1]] = r[0];
        }

        for (const auto& r : readCsv(d + "students.csv", 3)) {  // name,college,role,extras
            Student s;
            s.name = r[0]; s.collegeId = r[1]; s.targetRole = lower(r[2]);
            if (!w.colleges.count(s.collegeId)) throw std::runtime_error("students.csv: unknown college " + s.collegeId);
            if (!w.roles.count(s.targetRole)) throw std::runtime_error("students.csv: unknown role " + s.targetRole);
            s.extras = parseProfile(r.size() > 3 ? r[3] : "", "students.csv:" + s.name);
            w.students.push_back(s);
        }

        for (const auto& r : readCsv(d + "resources.csv", 5)) {  // skill,title,hours,provides,source
            Resource x;
            x.skill = reg.normalize(r[0]); x.title = r[1]; x.hours = std::stoi(r[2]);
            x.provides = toLevel(std::stoi(r[3])); x.source = r[4];
            warnIfUnknown(x.skill, "resources.csv");
            w.resources.push_back(x);
        }
        return w;
    }

private:
    static void warnIfUnknown(const std::string& skill, const std::string& ctx) {
        if (!SkillRegistry::instance().known(skill))
            std::cerr << "warning: unknown skill '" << skill << "' in " << ctx << "\n";
    }
};
