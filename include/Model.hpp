#pragma once
// Domain model: polymorphic Course and Role types, plus College, Student, World.
#include "Common.hpp"
#include "Skill.hpp"
#include "SkillGraph.hpp"

// ---------- Courses (polymorphic) ----------
struct Topic { std::string skill; Level declared; };

class Course {
public:
    Course(std::string code, std::string title, std::vector<Topic> topics)
        : code_(std::move(code)), title_(std::move(title)), topics_(std::move(topics)) {}
    virtual ~Course() = default;

    virtual std::string type() const = 0;
    // Highest proficiency this course *format* can realistically deliver.
    virtual Level cap() const = 0;

    // A theory course that "declares" Proficient still only delivers Working.
    Level delivered(const Topic& t) const { return toLevel(std::min(lv(t.declared), lv(cap()))); }

    const std::string& code() const { return code_; }
    const std::string& title() const { return title_; }
    const std::vector<Topic>& topics() const { return topics_; }

private:
    std::string code_, title_;
    std::vector<Topic> topics_;
};

class TheoryCourse : public Course {
public:
    using Course::Course;
    std::string type() const override { return "theory"; }
    Level cap() const override { return Level::Working; }
};
class LabCourse : public Course {
public:
    using Course::Course;
    std::string type() const override { return "lab"; }
    Level cap() const override { return Level::Proficient; }
};
// Only some students take electives, so they guarantee exposure only.
class ElectiveCourse : public Course {
public:
    using Course::Course;
    std::string type() const override { return "elective"; }
    Level cap() const override { return Level::Awareness; }
};

inline std::shared_ptr<const Course> makeCourse(const std::string& type, std::string code,
                                                std::string title, std::vector<Topic> topics) {
    if (type == "theory")   return std::make_shared<TheoryCourse>(std::move(code), std::move(title), std::move(topics));
    if (type == "lab")      return std::make_shared<LabCourse>(std::move(code), std::move(title), std::move(topics));
    if (type == "elective") return std::make_shared<ElectiveCourse>(std::move(code), std::move(title), std::move(topics));
    throw std::runtime_error("Unknown course type: " + type);
}

// ---------- Roles (polymorphic) ----------
struct Requirement { Level level; double weight; };

class Role {
public:
    Role(std::string name, std::map<std::string, Requirement> reqs)
        : name_(std::move(name)), reqs_(std::move(reqs)) {}
    virtual ~Role() = default;

    virtual std::string family() const = 0;
    // Skills that matter extra for this family of roles (weight boost).
    virtual std::set<std::string> coreSkills() const = 0;

    double effectiveWeight(const std::string& skill) const {
        auto it = reqs_.find(skill);
        if (it == reqs_.end()) return 0.0;
        return it->second.weight * (coreSkills().count(skill) ? 1.25 : 1.0);
    }
    const std::string& name() const { return name_; }
    const std::map<std::string, Requirement>& requirements() const { return reqs_; }

private:
    std::string name_;
    std::map<std::string, Requirement> reqs_;
};

class SoftwareRole : public Role {
public:
    using Role::Role;
    std::string family() const override { return "software"; }
    std::set<std::string> coreSkills() const override { return {"dsa", "oop", "git"}; }
};
class DataRole : public Role {
public:
    using Role::Role;
    std::string family() const override { return "data"; }
    std::set<std::string> coreSkills() const override { return {"python", "sql", "statistics"}; }
};
class WebRole : public Role {
public:
    using Role::Role;
    std::string family() const override { return "web"; }
    std::set<std::string> coreSkills() const override { return {"html css", "javascript", "git"}; }
};

// Factory: creates the right Role subclass from the "family" column of roles.csv.
struct RoleFactory {
    static std::shared_ptr<const Role> create(const std::string& family, const std::string& name,
                                              std::map<std::string, Requirement> reqs) {
        if (family == "software") return std::make_shared<SoftwareRole>(name, std::move(reqs));
        if (family == "data")     return std::make_shared<DataRole>(name, std::move(reqs));
        if (family == "web")      return std::make_shared<WebRole>(name, std::move(reqs));
        throw std::runtime_error("Unknown role family: " + family);
    }
};

// ---------- College, Student, Resource, World ----------
struct College {
    std::string id, name;
    double studentsPerFaculty = 0;  // higher = worse
    double labScore = 0;            // 0..1, higher = better
    double placementRate = 0;       // 0..1, higher = better
    double rural = 0;               // 0 or 1 (or a fraction)
    std::vector<std::shared_ptr<const Course>> courses;

    // Best level the *curriculum* delivers for each skill.
    Profile coverage() const {
        Profile p;
        for (const auto& c : courses)
            for (const auto& t : c->topics()) {
                Level d = c->delivered(t);
                if (lv(d) > lv(levelOf(p, t.skill))) p[t.skill] = d;
            }
        return p;
    }
};

struct Student {
    std::string name, collegeId, targetRole;
    Profile extras;  // self-learned skills, certificates, projects
};

struct Resource {  // a free learning resource
    std::string skill, title;
    int hours = 0;
    Level provides = Level::None;  // level reached after finishing it
    std::string source;
};

struct World {
    std::map<std::string, College> colleges;
    std::vector<Student> students;
    std::map<std::string, std::shared_ptr<const Role>> roles;
    std::map<std::string, std::shared_ptr<const Course>> catalog;  // course code -> course
    std::map<std::string, std::string> courseHome;                 // course code -> college id
    SkillGraph<std::string> graph;
    std::vector<Resource> resources;
};
