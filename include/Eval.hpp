#pragma once
// Validation: precision / recall of TopicMatcher against a hand-labelled sample.
#include "DataLoader.hpp"

struct MatchEval {
    int tp = 0, fp = 0, fn = 0;
    std::vector<std::string> errors;
    double precision() const { return tp + fp ? double(tp) / (tp + fp) : 1.0; }
    double recall()    const { return tp + fn ? double(tp) / (tp + fn) : 1.0; }
    double f1() const { double p = precision(), r = recall(); return p + r > 0 ? 2 * p * r / (p + r) : 0.0; }
};

inline MatchEval evaluateMatcher(const std::string& labeledCsv) {
    MatchEval ev;
    for (const auto& row : DataLoader::readCsv(labeledCsv, 1)) {  // text,expected(;-separated)
        std::set<std::string> expected;
        if (row.size() > 1)
            for (const auto& e : split(row[1], ';'))
                if (!trim(e).empty()) expected.insert(SkillRegistry::instance().normalize(e));
        std::set<std::string> got = TopicMatcher::match(row[0]);
        for (const auto& g : got) {
            if (expected.count(g)) ++ev.tp;
            else { ++ev.fp; ev.errors.push_back("false positive '" + g + "' in: " + row[0]); }
        }
        for (const auto& e : expected)
            if (!got.count(e)) { ++ev.fn; ev.errors.push_back("missed '" + e + "' in: " + row[0]); }
    }
    return ev;
}
