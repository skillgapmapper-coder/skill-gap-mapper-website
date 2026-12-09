#pragma once
#include "Common.hpp"

// Singleton: the single source of truth for skills, demand weights and synonyms.
class SkillRegistry {
public:
    static SkillRegistry& instance() { static SkillRegistry r; return r; }

    void clear() { demand_.clear(); alias_.clear(); }
    void addSkill(const std::string& name, double demand) { demand_[lower(trim(name))] = demand; }
    void addAlias(const std::string& alias, const std::string& canonical) {
        alias_[lower(trim(alias))] = lower(trim(canonical));
    }

    // "Object Oriented Programming" / "OOPS" -> "oop"
    std::string normalize(const std::string& raw) const {
        std::string k = lower(trim(raw));
        auto it = alias_.find(k);
        return it == alias_.end() ? k : it->second;
    }
    bool known(const std::string& s) const { return demand_.count(normalize(s)) > 0; }
    // Time-decay weight: >1 means rising demand, <1 means fading demand.
    double demand(const std::string& s) const {
        auto it = demand_.find(normalize(s));
        return it == demand_.end() ? 1.0 : it->second;
    }
    const std::map<std::string, double>& skills() const { return demand_; }
    const std::map<std::string, std::string>& aliases() const { return alias_; }

private:
    SkillRegistry() = default;
    SkillRegistry(const SkillRegistry&) = delete;
    SkillRegistry& operator=(const SkillRegistry&) = delete;
    std::map<std::string, double> demand_;
    std::map<std::string, std::string> alias_;
};

// Maps a free-text syllabus line to canonical skills by whole-phrase matching
// against skill names and aliases. Transparent and explainable (no ML).
class TopicMatcher {
public:
    static std::set<std::string> match(const std::string& text) {
        const auto& reg = SkillRegistry::instance();
        const std::string hay = " " + clean(text) + " ";
        std::set<std::string> found;
        for (const auto& kv : reg.skills())
            if (hay.find(" " + clean(kv.first) + " ") != std::string::npos) found.insert(kv.first);
        for (const auto& kv : reg.aliases())
            if (hay.find(" " + clean(kv.first) + " ") != std::string::npos) found.insert(kv.second);
        return found;
    }

private:
    static std::string clean(const std::string& s) {
        std::string t;
        for (char c : s) {
            unsigned char u = static_cast<unsigned char>(c);
            t += (std::isalnum(u) || c == '+' || c == '#') ? static_cast<char>(std::tolower(u)) : ' ';
        }
        std::istringstream in(t);
        std::string w, out;
        while (in >> w) { if (!out.empty()) out += ' '; out += w; }
        return out;
    }
};
