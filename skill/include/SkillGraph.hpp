#pragma once
#include "Common.hpp"

// Directed prerequisite graph, templated on the node type.
// Edge (prereq -> skill): you need `prereq` before `skill`.
template <typename T>
class SkillGraph {
public:
    void addEdge(const T& prereq, const T& skill) { prereq_[skill].insert(prereq); }

    std::set<T> direct(const T& s) const {
        auto it = prereq_.find(s);
        return it == prereq_.end() ? std::set<T>{} : it->second;
    }
    // Transitive prerequisites (cycle-safe).
    std::set<T> allPrereqs(const T& s) const {
        std::set<T> seen;
        collect(s, seen);
        return seen;
    }
    // Orders `nodes` so that prerequisites come first (DFS post-order, cycle-safe).
    std::vector<T> topoOrder(const std::set<T>& nodes) const {
        std::vector<T> out;
        std::set<T> done;
        for (const T& n : nodes) visit(n, nodes, done, out);
        return out;
    }

private:
    void collect(const T& s, std::set<T>& seen) const {
        auto it = prereq_.find(s);
        if (it == prereq_.end()) return;
        for (const T& p : it->second)
            if (seen.insert(p).second) collect(p, seen);
    }
    void visit(const T& n, const std::set<T>& among, std::set<T>& done, std::vector<T>& out) const {
        if (!done.insert(n).second) return;
        auto it = prereq_.find(n);
        if (it != prereq_.end())
            for (const T& p : it->second)
                if (among.count(p)) visit(p, among, done, out);
        out.push_back(n);
    }
    std::map<T, std::set<T>> prereq_;
};
