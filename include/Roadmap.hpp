#pragma once
// Personalised bridge roadmap: choose free resources that close the most
// weighted gap within an hours budget (multiple-choice 0/1 knapsack, one
// resource per skill), then order them so prerequisites come first.
#include "Analysis.hpp"

struct RoadmapStep { Resource res; Level from, to; int cumulativeHours; };
struct Roadmap {
    std::vector<RoadmapStep> steps;
    int hours = 0;
    double scoreBefore = 0, scoreAfter = 0;
};

inline Roadmap buildRoadmap(const World& w, const Student& s, const IScoringStrategy& strat, int budget) {
    const Role& role = *w.roles.at(s.targetRole);
    const StudentResult base = evaluateStudent(w, s, strat);
    const Profile& have = base.have;
    const auto& reg = SkillRegistry::instance();

    struct Need { Level target; double weight; };
    std::map<std::string, Need> needs;
    for (const auto& [skill, req] : role.requirements())
        if (lv(levelOf(have, skill)) < lv(req.level))
            needs[skill] = Need{req.level, role.effectiveWeight(skill) * reg.demand(skill)};

    // Missing prerequisites become needs too (Working level, half the dependent's weight).
    std::map<std::string, Need> extra;
    for (const auto& [skill, n] : needs)
        for (const auto& p : w.graph.allPrereqs(skill))
            if (lv(levelOf(have, p)) < lv(Level::Working)) {
                Need cand{Level::Working, n.weight * 0.5};
                auto it = extra.find(p);
                if (it == extra.end() || it->second.weight < cand.weight) extra[p] = cand;
            }
    for (const auto& [p, n] : extra) {
        auto it = needs.find(p);
        if (it == needs.end()) needs[p] = n;
        else {
            it->second.weight = std::max(it->second.weight, n.weight);
            if (lv(n.target) > lv(it->second.target)) it->second.target = n.target;
        }
    }

    // One group per needed skill; each option is a resource with a value.
    struct Opt { const Resource* r; double value; };
    std::vector<std::vector<Opt>> groups;
    std::vector<std::string> groupSkill;
    for (const auto& [skill, n] : needs) {
        std::vector<Opt> opts;
        for (const auto& r : w.resources) {
            if (r.skill != skill) continue;
            int gain = std::min(lv(r.provides), lv(n.target)) - lv(levelOf(have, skill));
            if (gain <= 0 || r.hours <= 0 || r.hours > budget) continue;
            opts.push_back(Opt{&r, n.weight * gain / lv(n.target)});
        }
        if (!opts.empty()) { groups.push_back(opts); groupSkill.push_back(skill); }
    }

    // Multiple-choice knapsack DP over hours.
    const size_t G = groups.size();
    const int B = std::max(0, budget);
    std::vector<std::vector<double>> dp(G + 1, std::vector<double>(B + 1, 0.0));
    std::vector<std::vector<int>> pick(G + 1, std::vector<int>(B + 1, -1));
    for (size_t g = 0; g < G; ++g)
        for (int h = 0; h <= B; ++h) {
            dp[g + 1][h] = dp[g][h];
            for (size_t k = 0; k < groups[g].size(); ++k) {
                int c = groups[g][k].r->hours;
                if (c > h) continue;
                double v = dp[g][h - c] + groups[g][k].value;
                if (v > dp[g + 1][h] + 1e-12) { dp[g + 1][h] = v; pick[g + 1][h] = int(k); }
            }
        }

    std::map<std::string, const Resource*> chosen;
    std::set<std::string> chosenSkills;
    for (size_t g = G, h = size_t(B); g >= 1; --g) {
        int k = pick[g][h];
        if (k >= 0) {
            chosen[groupSkill[g - 1]] = groups[g - 1][size_t(k)].r;
            chosenSkills.insert(groupSkill[g - 1]);
            h -= size_t(groups[g - 1][size_t(k)].r->hours);
        }
    }

    Roadmap out;
    Profile after = have;
    int cum = 0;
    for (const auto& skill : w.graph.topoOrder(chosenSkills)) {  // prerequisites first
        const Resource* r = chosen[skill];
        cum += r->hours;
        Level from = levelOf(after, skill);
        after[skill] = toLevel(std::max(lv(from), lv(r->provides)));
        out.steps.push_back(RoadmapStep{*r, from, after[skill], cum});
    }
    out.hours = cum;
    out.scoreBefore = base.score;
    out.scoreAfter = strat.score(role, after, w.graph).score;
    return out;
}
