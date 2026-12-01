#pragma once
// Student evaluation, the Opportunity Gap Index, fairness shrinkage,
// sensitivity analysis and department recommendations.
#include "Results.hpp"

// ---------- Student evaluation ----------
inline StudentResult evaluateStudent(const World& w, const Student& s, const IScoringStrategy& strat) {
    const College& c = w.colleges.at(s.collegeId);
    Profile have = c.coverage();
    for (const auto& [skill, level] : s.extras)
        if (lv(level) > lv(levelOf(have, skill))) have[skill] = level;

    StudentResult r;
    r.name = s.name; r.collegeId = s.collegeId; r.role = s.targetRole; r.have = have;
    r.detail = strat.score(*w.roles.at(s.targetRole), have, w.graph);
    r.score = r.detail.score;
    return r;
}

// ---------- Opportunity Gap Index ----------
// Order: skill gap, faculty load, lab shortage, placement shortfall, rural location.
using Weights = std::array<double, 5>;
inline const char* const WEIGHT_NAMES[5] = {"skill gap", "faculty load", "lab shortage",
                                            "placement shortfall", "rural location"};
inline Weights defaultWeights() { return {0.40, 0.15, 0.15, 0.20, 0.10}; }

struct GapStats {  // per-college sum of student gaps and student count
    std::map<std::string, std::pair<double, int>> perCollege;
    double global = 0;  // global mean gap
};

inline GapStats computeGapStats(const World& w, const IScoringStrategy& strat) {
    GapStats gs;
    double sum = 0; int n = 0;
    for (const auto& s : w.students) {
        double gap = 100.0 - evaluateStudent(w, s, strat).score;
        gs.perCollege[s.collegeId].first += gap;
        gs.perCollege[s.collegeId].second += 1;
        sum += gap; ++n;
    }
    gs.global = n ? sum / n : 0;
    return gs;
}

// Fairness: a college with few student records has its mean gap "shrunk" toward the
// global mean, shrunk = (n*avg + k*global)/(n+k), so thin data is neither over- nor
// under-penalised. Colleges with n < k are flagged low-confidence.
inline std::vector<CollegeResult> rankColleges(const World& w, const GapStats& gs,
                                               const Weights& wt, double k = 5.0) {
    double mn = 1e18, mx = -1e18, wsum = 0;
    for (const auto& kv : w.colleges) {
        mn = std::min(mn, kv.second.studentsPerFaculty);
        mx = std::max(mx, kv.second.studentsPerFaculty);
    }
    for (double x : wt) wsum += x;
    if (wsum <= 0) wsum = 1;

    std::vector<CollegeResult> out;
    for (const auto& [id, c] : w.colleges) {
        CollegeResult r;
        r.id = id; r.name = c.name;
        auto it = gs.perCollege.find(id);
        r.n = it == gs.perCollege.end() ? 0 : it->second.second;
        r.avgGap = r.n ? it->second.first / r.n : gs.global;
        r.shrunkGap = (r.n * r.avgGap + k * gs.global) / (r.n + k);
        r.lowConfidence = r.n < k;
        double facNorm = mx > mn ? (c.studentsPerFaculty - mn) / (mx - mn) : 0.0;
        r.index = 100.0 * (wt[0] * r.shrunkGap / 100.0 + wt[1] * facNorm + wt[2] * (1.0 - c.labScore) +
                           wt[3] * (1.0 - c.placementRate) + wt[4] * c.rural) / wsum;
        out.push_back(r);
    }
    out = rankDesc(out, [](const CollegeResult& r) { return r.index; });
    for (size_t i = 0; i < out.size(); ++i) out[i].rank = int(i) + 1;
    return out;
}

// ---------- Sensitivity analysis ----------
struct SensitivityRow { std::string weight; int maxShift = 0; bool topChanged = false; };
struct SensitivityResult { std::vector<SensitivityRow> rows; double stablePct = 100; };

// Perturb each weight by +/-delta, re-rank, and measure how far colleges move.
inline SensitivityResult sensitivity(const World& w, const GapStats& gs, const Weights& base,
                                     double delta = 0.20) {
    auto ref = rankColleges(w, gs, base);
    std::map<std::string, int> refRank;
    for (const auto& r : ref) refRank[r.id] = r.rank;
    std::set<std::string> moved;

    SensitivityResult out;
    for (size_t i = 0; i < base.size(); ++i) {
        SensitivityRow row; row.weight = WEIGHT_NAMES[i];
        for (int sign : {-1, 1}) {
            Weights t = base;
            t[i] *= 1.0 + sign * delta;
            auto now = rankColleges(w, gs, t);
            if (!now.empty() && !ref.empty() && now.front().id != ref.front().id) row.topChanged = true;
            for (const auto& r : now) {
                int shift = std::abs(r.rank - refRank[r.id]);
                row.maxShift = std::max(row.maxShift, shift);
                if (shift > 0) moved.insert(r.id);
            }
        }
        out.rows.push_back(row);
    }
    if (!ref.empty()) out.stablePct = 100.0 * double(ref.size() - moved.size()) / double(ref.size());
    return out;
}

// ---------- Department-level syllabus recommendations ----------
inline std::string actionFor(const DeptItem& d) {
    if (d.have == Level::None)
        return "Introduce a unit on " + d.skill + " (target: " + levelName(d.need) + ")";
    if (d.need == Level::Proficient)
        return "Add a lab or project component so " + d.skill + " reaches Proficient";
    return "Deepen " + d.skill + " coverage from " + levelName(d.have) + " to " + levelName(d.need);
}

inline DeptReport buildDeptReport(const World& w, const College& c) {
    DeptReport d;
    d.collegeId = c.id; d.collegeName = c.name;
    const Profile cov = c.coverage();

    std::map<std::string, int> roleCount;  // roles this college's students are aiming for
    for (const auto& s : w.students) if (s.collegeId == c.id) roleCount[s.targetRole]++;

    std::map<std::string, DeptItem> acc;
    for (const auto& [roleName, count] : roleCount) {
        const Role& role = *w.roles.at(roleName);
        for (const auto& [skill, req] : role.requirements()) {
            Level have = levelOf(cov, skill);
            if (lv(have) >= lv(req.level)) continue;
            DeptItem& it = acc[skill];
            it.skill = skill; it.have = have;
            if (lv(req.level) > lv(it.need)) it.need = req.level;
            it.priority += count * role.effectiveWeight(skill) *
                           SkillRegistry::instance().demand(skill) * (lv(req.level) - lv(have));
        }
    }
    for (auto& kv : acc) { kv.second.action = actionFor(kv.second); d.items.push_back(kv.second); }
    d.items = rankDesc(d.items, [](const DeptItem& i) { return i.priority; });
    return d;
}
