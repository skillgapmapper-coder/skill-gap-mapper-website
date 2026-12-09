#pragma once
// Strategy pattern: interchangeable ways to score a skill profile against a role.
#include "Model.hpp"

struct ScoreResult {
    double score = 0;                    // 0..100 match
    std::map<std::string, double> gap;   // skill -> share (0..1) of total weight lost
};

class IScoringStrategy {
public:
    virtual ~IScoringStrategy() = default;
    virtual std::string name() const = 0;
    virtual ScoreResult score(const Role& role, const Profile& have,
                              const SkillGraph<std::string>& graph) const = 0;

protected:
    static ScoreResult finish(const std::map<std::string, double>& lost, double total, double got) {
        ScoreResult r;
        if (total <= 0) return r;
        r.score = 100.0 * got / total;
        for (const auto& kv : lost)
            if (kv.second > 1e-12) r.gap[kv.first] = kv.second / total;
        return r;
    }
};

// 1) Binary: a requirement is either met or not.
class WeightedMatch : public IScoringStrategy {
public:
    std::string name() const override { return "WeightedMatch (binary)"; }
    ScoreResult score(const Role& role, const Profile& have,
                      const SkillGraph<std::string>&) const override {
        double total = 0, got = 0;
        std::map<std::string, double> lost;
        for (const auto& [skill, req] : role.requirements()) {
            double w = role.effectiveWeight(skill);
            total += w;
            if (lv(levelOf(have, skill)) >= lv(req.level)) got += w;
            else lost[skill] = w;
        }
        return finish(lost, total, got);
    }
};

// 2) Partial credit: Awareness against a Proficient requirement earns 1/3.
class ProficiencyMatch : public IScoringStrategy {
public:
    std::string name() const override { return "ProficiencyMatch (partial credit)"; }
    ScoreResult score(const Role& role, const Profile& have,
                      const SkillGraph<std::string>&) const override {
        double total = 0, got = 0;
        std::map<std::string, double> lost;
        for (const auto& [skill, req] : role.requirements()) {
            double w = role.effectiveWeight(skill);
            double ratio = std::min(double(lv(levelOf(have, skill))) / std::max(1, lv(req.level)), 1.0);
            total += w; got += w * ratio; lost[skill] = w * (1 - ratio);
        }
        return finish(lost, total, got);
    }
};

// 3) Partial credit + market-demand weights + prerequisite propagation.
//    A skill held without its prerequisites is discounted (up to 50%), and the
//    discount cascades down the prerequisite graph.
class DemandGraphMatch : public IScoringStrategy {
public:
    std::string name() const override { return "DemandGraphMatch (proficiency + demand + prerequisites)"; }
    ScoreResult score(const Role& role, const Profile& have,
                      const SkillGraph<std::string>& g) const override {
        std::map<std::string, double> memo;
        std::set<std::string> stack;
        double total = 0, got = 0;
        std::map<std::string, double> lost;
        for (const auto& [skill, req] : role.requirements()) {
            double w = role.effectiveWeight(skill) * SkillRegistry::instance().demand(skill);
            double eff = effective(skill, have, g, memo, stack);
            double ratio = std::min(eff / std::max(1, lv(req.level)), 1.0);
            total += w; got += w * ratio; lost[skill] = w * (1 - ratio);
        }
        return finish(lost, total, got);
    }

private:
    static double effective(const std::string& s, const Profile& have, const SkillGraph<std::string>& g,
                            std::map<std::string, double>& memo, std::set<std::string>& stack) {
        auto m = memo.find(s);
        if (m != memo.end()) return m->second;
        double base = lv(levelOf(have, s));
        if (!stack.insert(s).second) return base;  // cycle guard
        auto pre = g.direct(s);
        if (!pre.empty() && base > 0) {
            int weak = 0;
            for (const auto& p : pre)
                if (effective(p, have, g, memo, stack) < lv(Level::Working)) ++weak;
            base *= 1.0 - 0.5 * double(weak) / double(pre.size());
        }
        stack.erase(s);
        return memo[s] = base;
    }
};
