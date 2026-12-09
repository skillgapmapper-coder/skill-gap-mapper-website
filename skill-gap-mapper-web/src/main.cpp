// Curriculum-to-Industry Skill Gap Mapper with Equity Index
// Usage:  ./skillgap [data_dir]            interactive menu
//         ./skillgap [data_dir] --batch    run everything and export to ./out
#include <filesystem>
#include <initializer_list>

#include "Analysis.hpp"
#include "DataLoader.hpp"
#include "Eval.hpp"
#include "Report.hpp"
#include "Roadmap.hpp"
#include "Simulator.hpp"

namespace fs = std::filesystem;

class App {
public:
    explicit App(const std::string& dir) : dir_(dir), w_(DataLoader::load(dir)) {
        strategies_.push_back(std::make_unique<WeightedMatch>());
        strategies_.push_back(std::make_unique<ProficiencyMatch>());
        strategies_.push_back(std::make_unique<DemandGraphMatch>());
    }

    void runMenu() {
        for (;;) {
            std::cout << "\n=== Skill Gap Mapper ===  (strategy: " << strat().name() << ")\n"
                         " 1. Student gap report\n 2. Compare scoring strategies\n"
                         " 3. College equity ranking\n 4. Sensitivity analysis\n"
                         " 5. Bridge roadmap for a student\n 6. Department report\n"
                         " 7. Simulate adopting a course\n 8. Validate topic matcher\n"
                         " 9. Change scoring strategy / equity weights\n 10. Export reports to ./out\n"
                         " 0. Exit\n";
            switch (askInt("Choice: ", 0, 10)) {
                case 0: return;
                case 1: studentReport(); break;
                case 2: compareStrategies(); break;
                case 3: collegeRanking(); break;
                case 4: sensitivityReport(); break;
                case 5: roadmap(); break;
                case 6: deptReport(); break;
                case 7: simulate(); break;
                case 8: validate(); break;
                case 9: settings(); break;
                case 10: exportAll("out"); break;
            }
        }
    }

    void runBatch() {
        std::cout << "== Strategy comparison ==\n"; compareStrategies();
        std::cout << "\n== College equity ranking ==\n"; collegeRanking();
        std::cout << "\n== Sensitivity ==\n"; sensitivityReport();
        std::cout << "\n== Validation ==\n"; validate();
        std::cout << "\n== Department reports ==";
        TextReport t(std::cout);
        for (const auto& kv : w_.colleges) buildDeptReport(w_, kv.second).accept(t);
        std::cout << "\n== Roadmaps (80 h budget) ==\n";
        for (const auto& s : w_.students) printRoadmap(s, 80);
        std::cout << "\n== Best course adoption for the neediest college ==\n";
        auto ranked = rankColleges(w_, computeGapStats(w_, strat()), wt_);
        printCandidates(ranked.front().id, 3);
        std::cout << "\n";
        exportAll("out");
    }

private:
    const IScoringStrategy& strat() const { return *strategies_[cur_]; }

    static int askInt(const std::string& prompt, int lo, int hi) {
        for (;;) {
            std::cout << prompt;
            std::string line;
            if (!std::getline(std::cin, line)) throw std::runtime_error("input closed");
            try { int v = std::stoi(line); if (v >= lo && v <= hi) return v; } catch (...) {}
            std::cout << "Enter a number between " << lo << " and " << hi << ".\n";
        }
    }
    static std::string askLine(const std::string& prompt) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) throw std::runtime_error("input closed");
        return trim(line);
    }

    const Student& pickStudent() const {
        for (size_t i = 0; i < w_.students.size(); ++i)
            std::cout << " " << i + 1 << ". " << w_.students[i].name << " (" << w_.students[i].collegeId
                      << ", " << w_.students[i].targetRole << ")\n";
        return w_.students[size_t(askInt("Student number: ", 1, int(w_.students.size()))) - 1];
    }
    std::string pickCollege() const {
        for (const auto& kv : w_.colleges) std::cout << " " << kv.first << "  " << kv.second.name << "\n";
        for (;;) {
            std::string id = askLine("College id: ");
            if (w_.colleges.count(id)) return id;
            std::cout << "Unknown id.\n";
        }
    }

    void studentReport() {
        TextReport t(std::cout);
        evaluateStudent(w_, pickStudent(), strat()).accept(t);
    }

    void compareStrategies() {
        std::cout << std::left << std::setw(10) << "Student";
        for (const auto& s : strategies_) std::cout << std::setw(24) << s->name().substr(0, s->name().find(' '));
        std::cout << "\n";
        for (const auto& st : w_.students) {
            std::cout << std::setw(10) << st.name;
            for (const auto& s : strategies_) std::cout << std::setw(24) << fmt(evaluateStudent(w_, st, *s).score);
            std::cout << "\n";
        }
    }

    void collegeRanking() {
        TextReport t(std::cout);
        for (const auto& r : rankColleges(w_, computeGapStats(w_, strat()), wt_)) r.accept(t);
    }

    void sensitivityReport() {
        auto res = sensitivity(w_, computeGapStats(w_, strat()), wt_);
        std::cout << "Each weight changed by +/-20% (others renormalised):\n";
        for (const auto& r : res.rows)
            std::cout << "  " << std::left << std::setw(22) << r.weight << " max rank shift: " << r.maxShift
                      << "   neediest college changes: " << (r.topChanged ? "yes" : "no") << "\n";
        std::cout << "Colleges whose rank never moved: " << fmt(res.stablePct) << "%\n";
    }

    void printRoadmap(const Student& s, int budget) const {
        Roadmap rm = buildRoadmap(w_, s, strat(), budget);
        std::cout << "\nRoadmap for " << s.name << " -> " << s.targetRole << " (budget " << budget << " h)\n"
                  << "  score " << fmt(rm.scoreBefore) << " -> " << fmt(rm.scoreAfter)
                  << " using " << rm.hours << " h\n";
        if (rm.steps.empty()) std::cout << "  Nothing to add within this budget.\n";
        int i = 1;
        for (const auto& st : rm.steps)
            std::cout << "  " << i++ << ". [" << st.res.skill << "] " << st.res.title << " - " << st.res.hours
                      << " h, " << levelName(st.from) << " -> " << levelName(st.to)
                      << " (cumulative " << st.cumulativeHours << " h)  <" << st.res.source << ">\n";
    }
    void roadmap() { const Student& s = pickStudent(); printRoadmap(s, askInt("Hours budget (1-500): ", 1, 500)); }

    void deptReport() {
        TextReport t(std::cout);
        buildDeptReport(w_, w_.colleges.at(pickCollege())).accept(t);
    }

    void printCandidates(const std::string& id, size_t top) const {
        auto cands = adoptionCandidates(w_, id, strat(), wt_);
        std::cout << "Courses that would help " << w_.colleges.at(id).name << " most:\n";
        for (size_t i = 0; i < std::min(top, cands.size()); ++i) {
            const auto& c = cands[i];
            std::cout << "  " << c.courseCode << " \"" << c.courseTitle << "\" (from " << c.homeCollege << "): "
                      << "avg gap " << fmt(c.gapBefore) << " -> " << fmt(c.gapAfter)
                      << ", index " << fmt(c.idxBefore) << " -> " << fmt(c.idxAfter)
                      << ", rank " << c.rankBefore << " -> " << c.rankAfter << "\n";
        }
    }
    void simulate() { printCandidates(pickCollege(), 5); }

    void validate() {
        MatchEval ev = evaluateMatcher(dir_ + "/labeled_topics.csv");
        std::cout << "TopicMatcher vs hand labels: precision " << fmt(ev.precision() * 100) << "%, recall "
                  << fmt(ev.recall() * 100) << "%, F1 " << fmt(ev.f1() * 100) << "%  (TP " << ev.tp
                  << ", FP " << ev.fp << ", FN " << ev.fn << ")\n";
        for (const auto& e : ev.errors) std::cout << "  - " << e << "\n";
    }

    void settings() {
        for (size_t i = 0; i < strategies_.size(); ++i)
            std::cout << " " << i + 1 << ". " << strategies_[i]->name() << "\n";
        cur_ = size_t(askInt("Strategy: ", 1, int(strategies_.size()))) - 1;
        if (askLine("Edit equity weights? (y/n): ") == "y")
            for (size_t i = 0; i < wt_.size(); ++i) {
                std::string v = askLine(std::string("  ") + WEIGHT_NAMES[i] + " [" + fmt(wt_[i], 2) + "]: ");
                if (!v.empty()) { try { wt_[i] = std::max(0.0, std::stod(v)); } catch (...) {} }
            }
    }

    void emitAll(ReportVisitor& v) const {
        for (const auto& s : w_.students) evaluateStudent(w_, s, strat()).accept(v);
        for (const auto& r : rankColleges(w_, computeGapStats(w_, strat()), wt_)) r.accept(v);
        for (const auto& kv : w_.colleges) buildDeptReport(w_, kv.second).accept(v);
    }
    void exportAll(const std::string& out) const {
        fs::create_directories(out);
        std::ofstream t(out + "/report.txt"), c(out + "/report.csv"), h(out + "/report.html");
        TextReport tr(t); CsvReport cr(c); HtmlReport hr(h);
        for (ReportVisitor* v : std::initializer_list<ReportVisitor*>{&tr, &cr, &hr}) emitAll(*v);
        std::cout << "Wrote " << out << "/report.txt, report.csv, report.html\n";
    }

    std::string dir_;
    World w_;
    std::vector<std::unique_ptr<IScoringStrategy>> strategies_;
    size_t cur_ = 2;  // default: DemandGraphMatch
    Weights wt_ = defaultWeights();
};

int main(int argc, char** argv) {
    std::string dir = "data";
    bool batch = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--batch") batch = true; else dir = a;
    }
    try {
        App app(dir);
        if (batch) app.runBatch(); else app.runMenu();
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
