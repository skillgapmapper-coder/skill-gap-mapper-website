#pragma once
// Visitor pattern: three report formats over the same result records.
#include "Results.hpp"

inline std::vector<std::pair<std::string, double>> topGaps(const std::map<std::string, double>& gaps, size_t n) {
    std::vector<std::pair<std::string, double>> v(gaps.begin(), gaps.end());
    std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (v.size() > n) v.resize(n);
    return v;
}

class TextReport : public ReportVisitor {
public:
    explicit TextReport(std::ostream& o) : o_(o) {}
    void visit(const StudentResult& r) override {
        o_ << "Student: " << r.name << " (" << r.collegeId << ") -> " << r.role << "\n"
           << "  Match score: " << fmt(r.score) << "/100\n";
        auto gaps = topGaps(r.detail.gap, 5);
        if (gaps.empty()) { o_ << "  No gaps for this role.\n"; return; }
        o_ << "  Biggest gaps (share of total weight lost):\n";
        for (const auto& g : gaps) o_ << "    - " << g.first << ": " << fmt(g.second * 100) << "%\n";
    }
    void visit(const CollegeResult& r) override {
        o_ << "#" << r.rank << "  " << r.name << " (" << r.id << ")  need index " << fmt(r.index)
           << "  | avg gap " << fmt(r.avgGap) << "% (shrunk " << fmt(r.shrunkGap) << "%)  | students " << r.n
           << (r.lowConfidence ? "  [low data: gap shrunk toward global mean]" : "") << "\n";
    }
    void visit(const DeptReport& d) override {
        o_ << "\nDepartment report: " << d.collegeName << " (" << d.collegeId << ")\n";
        if (d.items.empty()) { o_ << "  Curriculum meets every requirement of its students' target roles.\n"; return; }
        int i = 1;
        for (const auto& it : d.items)
            o_ << "  " << i++ << ". " << it.action << "  [now: " << levelName(it.have)
               << ", priority " << fmt(it.priority, 2) << "]\n";
    }

private:
    std::ostream& o_;
};

class CsvReport : public ReportVisitor {
public:
    explicit CsvReport(std::ostream& o) : o_(o) {}
    void visit(const StudentResult& r) override {
        if (!hs_) { o_ << "type,student,college,role,score\n"; hs_ = true; }
        o_ << "student," << q(r.name) << "," << r.collegeId << "," << q(r.role) << "," << fmt(r.score, 2) << "\n";
    }
    void visit(const CollegeResult& r) override {
        if (!hc_) { o_ << "type,rank,id,name,students,avg_gap,shrunk_gap,index,low_confidence\n"; hc_ = true; }
        o_ << "college," << r.rank << "," << r.id << "," << q(r.name) << "," << r.n << ","
           << fmt(r.avgGap, 2) << "," << fmt(r.shrunkGap, 2) << "," << fmt(r.index, 2) << ","
           << (r.lowConfidence ? 1 : 0) << "\n";
    }
    void visit(const DeptReport& d) override {
        if (!hd_) { o_ << "type,college,skill,have,need,priority,action\n"; hd_ = true; }
        for (const auto& it : d.items)
            o_ << "dept," << d.collegeId << "," << q(it.skill) << "," << levelName(it.have) << ","
               << levelName(it.need) << "," << fmt(it.priority, 2) << "," << q(it.action) << "\n";
    }

private:
    static std::string q(const std::string& s) {
        std::string r = "\"";
        for (char c : s) { if (c == '"') r += "\"\""; else r += c; }
        return r + "\"";
    }
    std::ostream& o_;
    bool hs_ = false, hc_ = false, hd_ = false;
};

class HtmlReport : public ReportVisitor {
public:
    explicit HtmlReport(std::ostream& o) : o_(o) {
        o_ << "<!doctype html><meta charset=utf-8><title>Skill Gap Report</title>"
              "<style>body{font-family:sans-serif;max-width:860px;margin:2rem auto;padding:0 1rem}"
              ".card{border:1px solid #bbb;border-radius:8px;padding:.7rem 1rem;margin:.6rem 0}"
              ".low{color:#b45309}</style><h1>Skill Gap &amp; Equity Report</h1>\n";
    }
    void visit(const StudentResult& r) override {
        o_ << "<div class=card><b>" << esc(r.name) << "</b> (" << esc(r.collegeId) << ") &rarr; "
           << esc(r.role) << "<br>Match score: <b>" << fmt(r.score) << "/100</b><ul>";
        for (const auto& g : topGaps(r.detail.gap, 5))
            o_ << "<li>" << esc(g.first) << ": " << fmt(g.second * 100) << "% of weight lost</li>";
        o_ << "</ul></div>\n";
    }
    void visit(const CollegeResult& r) override {
        o_ << "<div class=card><b>#" << r.rank << " " << esc(r.name) << "</b> (" << esc(r.id)
           << ")<br>Need index <b>" << fmt(r.index) << "</b> &middot; avg gap " << fmt(r.avgGap)
           << "% &middot; students " << r.n;
        if (r.lowConfidence) o_ << " <span class=low>low data (shrunk toward global mean)</span>";
        o_ << "</div>\n";
    }
    void visit(const DeptReport& d) override {
        o_ << "<div class=card><b>Department report: " << esc(d.collegeName) << "</b><ol>";
        for (const auto& it : d.items)
            o_ << "<li>" << esc(it.action) << " (priority " << fmt(it.priority, 2) << ")</li>";
        o_ << "</ol></div>\n";
    }

private:
    static std::string esc(const std::string& s) {
        std::string r;
        for (char c : s) {
            if (c == '&') r += "&amp;"; else if (c == '<') r += "&lt;"; else if (c == '>') r += "&gt;";
            else r += c;
        }
        return r;
    }
    std::ostream& o_;
};
