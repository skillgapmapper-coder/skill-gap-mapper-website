#pragma once
// Result records. Each is a Visitor "element": it accepts a ReportVisitor,
// so new report formats can be added without touching the analysis code.
#include "Model.hpp"
#include "Scoring.hpp"

struct StudentResult;
struct CollegeResult;
struct DeptReport;

class ReportVisitor {
public:
    virtual ~ReportVisitor() = default;
    virtual void visit(const StudentResult&) = 0;
    virtual void visit(const CollegeResult&) = 0;
    virtual void visit(const DeptReport&) = 0;
};

struct StudentResult {
    std::string name, collegeId, role;
    double score = 0;
    ScoreResult detail;
    Profile have;
    void accept(ReportVisitor& v) const { v.visit(*this); }
};

struct CollegeResult {
    std::string id, name;
    int n = 0;                    // students evaluated
    double avgGap = 0;            // raw mean gap (0..100)
    double shrunkGap = 0;         // gap after small-sample shrinkage
    double index = 0;             // Opportunity Gap Index (0..100, higher = needier)
    int rank = 0;                 // 1 = neediest
    bool lowConfidence = false;
    void accept(ReportVisitor& v) const { v.visit(*this); }
};

struct DeptItem {
    std::string skill, action;
    Level have = Level::None, need = Level::None;
    double priority = 0;
};

struct DeptReport {
    std::string collegeId, collegeName;
    std::vector<DeptItem> items;
    void accept(ReportVisitor& v) const { v.visit(*this); }
};
