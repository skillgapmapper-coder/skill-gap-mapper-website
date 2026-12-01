#pragma once
// What-if simulation: "what happens to this college's index if it adopts course X?"
#include "Analysis.hpp"

struct SimOutcome {
    std::string courseCode, courseTitle, homeCollege;
    double gapBefore = 0, gapAfter = 0, idxBefore = 0, idxAfter = 0;
    int rankBefore = 0, rankAfter = 0;
};

inline SimOutcome simulateAdoption(const World& w, const std::string& collegeId,
                                   const std::shared_ptr<const Course>& course,
                                   const IScoringStrategy& strat, const Weights& wt) {
    auto find = [&](const std::vector<CollegeResult>& v) {
        for (const auto& r : v) if (r.id == collegeId) return r;
        throw std::runtime_error("college not found: " + collegeId);
    };
    CollegeResult before = find(rankColleges(w, computeGapStats(w, strat), wt));

    World w2 = w;  // cheap copy: courses are shared_ptr
    w2.colleges.at(collegeId).courses.push_back(course);
    CollegeResult after = find(rankColleges(w2, computeGapStats(w2, strat), wt));

    SimOutcome o;
    o.courseCode = course->code(); o.courseTitle = course->title();
    auto home = w.courseHome.find(course->code());
    o.homeCollege = home == w.courseHome.end() ? "" : home->second;
    o.gapBefore = before.avgGap; o.gapAfter = after.avgGap;
    o.idxBefore = before.index;  o.idxAfter = after.index;
    o.rankBefore = before.rank;  o.rankAfter = after.rank;
    return o;
}

// Try every course from other colleges; return outcomes sorted by lowest resulting index.
inline std::vector<SimOutcome> adoptionCandidates(const World& w, const std::string& collegeId,
                                                  const IScoringStrategy& strat, const Weights& wt) {
    std::set<std::string> owned;
    for (const auto& c : w.colleges.at(collegeId).courses) owned.insert(c->code());
    std::vector<SimOutcome> out;
    for (const auto& [code, course] : w.catalog) {
        if (owned.count(code)) continue;
        out.push_back(simulateAdoption(w, collegeId, course, strat, wt));
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const SimOutcome& a, const SimOutcome& b) { return a.idxAfter < b.idxAfter; });
    return out;
}
