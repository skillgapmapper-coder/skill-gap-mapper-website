// Minimal dependency-free unit tests. Run: make test
#include "Analysis.hpp"
#include "Roadmap.hpp"
#include "Simulator.hpp"

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
    std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; } } while (0)
#define NEAR(a, b) CHECK(std::fabs((a) - (b)) < 1e-6)

static void setupRegistry() {
    auto& r = SkillRegistry::instance();
    r.clear();
    for (const char* s : {"a", "b", "c", "git"}) r.addSkill(s, 1.0);
    r.addAlias("obj", "a");
    r.addAlias("github", "git");
}

static void testRegistryAndMatcher() {
    setupRegistry();
    CHECK(SkillRegistry::instance().normalize("  OBJ ") == "a");
    CHECK(SkillRegistry::instance().known("GitHub"));
    auto m = TopicMatcher::match("Using GitHub for team projects");
    CHECK(m.size() == 1 && m.count("git") == 1);
    CHECK(TopicMatcher::match("Digital electronics").empty());
}

static void testGraph() {
    SkillGraph<std::string> g;
    g.addEdge("a", "b"); g.addEdge("b", "c");
    auto pre = g.allPrereqs("c");
    CHECK(pre.count("a") == 1 && pre.count("b") == 1 && pre.size() == 2);
    auto order = g.topoOrder({"c", "a", "b"});
    CHECK(order.size() == 3 && order[0] == "a" && order[1] == "b" && order[2] == "c");
    g.addEdge("c", "a");  // introduce a cycle: must still terminate
    CHECK(g.allPrereqs("a").size() >= 1);
}

static std::shared_ptr<const Role> twoSkillRole() {
    return RoleFactory::create("software", "r",
        {{"a", Requirement{Level::Working, 1.0}}, {"b", Requirement{Level::Working, 1.0}}});
}

static void testStrategies() {
    setupRegistry();
    auto role = twoSkillRole();
    SkillGraph<std::string> g;
    WeightedMatch wm; ProficiencyMatch pm; DemandGraphMatch dg;

    Profile full{{"a", Level::Working}, {"b", Level::Working}};
    NEAR(wm.score(*role, full, g).score, 100.0);
    NEAR(pm.score(*role, full, g).score, 100.0);

    Profile half{{"a", Level::Working}};
    NEAR(wm.score(*role, half, g).score, 50.0);
    NEAR(pm.score(*role, half, g).score, 50.0);

    Profile partial{{"a", Level::Working}, {"b", Level::Awareness}};
    NEAR(wm.score(*role, partial, g).score, 50.0);
    NEAR(pm.score(*role, partial, g).score, 75.0);

    // Prerequisite propagation: b needs a. Holding b without a must score lower.
    SkillGraph<std::string> g2;
    g2.addEdge("a", "b");
    Profile noPrereq{{"b", Level::Working}};
    CHECK(dg.score(*role, noPrereq, g2).score < pm.score(*role, noPrereq, g2).score);
    NEAR(dg.score(*role, full, g2).score, 100.0);
}

static World smallWorld(int studentsInC2) {
    setupRegistry();
    World w;
    College c1; c1.id = "C1"; c1.name = "Big"; c1.studentsPerFaculty = 20; c1.labScore = 0.8; c1.placementRate = 0.8;
    College c2 = c1; c2.id = "C2"; c2.name = "Small";
    c1.courses.push_back(makeCourse("lab", "L1", "Lab", {Topic{"a", Level::Proficient}, Topic{"b", Level::Proficient}}));
    w.colleges["C1"] = c1; w.colleges["C2"] = c2;
    w.roles["r"] = twoSkillRole();
    for (int i = 0; i < 10; ++i) w.students.push_back(Student{"x" + std::to_string(i), "C1", "r", {}});
    for (int i = 0; i < studentsInC2; ++i) w.students.push_back(Student{"y" + std::to_string(i), "C2", "r", {}});
    w.resources.push_back(Resource{"a", "A basics", 10, Level::Working, "free"});
    w.resources.push_back(Resource{"b", "B basics", 10, Level::Working, "free"});
    return w;
}

static void testCurriculumCaps() {
    setupRegistry();
    auto theory = makeCourse("theory", "T", "T", {Topic{"a", Level::Proficient}});
    CHECK(theory->delivered(theory->topics()[0]) == Level::Working);   // theory cannot deliver Proficient
    auto elective = makeCourse("elective", "E", "E", {Topic{"a", Level::Proficient}});
    CHECK(elective->delivered(elective->topics()[0]) == Level::Awareness);
}

static void testFairnessShrinkage() {
    World w = smallWorld(1);  // C2 has a single (fully gapped) student
    WeightedMatch wm;
    GapStats gs = computeGapStats(w, wm);
    auto ranked = rankColleges(w, gs, defaultWeights());
    for (const auto& r : ranked) {
        if (r.id == "C2") {
            CHECK(r.lowConfidence);
            CHECK(r.shrunkGap < r.avgGap);       // pulled toward the global mean
            CHECK(r.shrunkGap > gs.global);      // ...but not past it
        }
    }
}

static void testSensitivity() {
    World w = smallWorld(10);
    WeightedMatch wm;
    GapStats gs = computeGapStats(w, wm);
    NEAR(sensitivity(w, gs, defaultWeights(), 0.0).stablePct, 100.0);   // no perturbation, no movement
    auto s = sensitivity(w, gs, defaultWeights(), 0.2);
    CHECK(s.rows.size() == 5);
}

static void testRoadmap() {
    World w = smallWorld(2);
    ProficiencyMatch pm;
    const Student& s = w.students.back();  // a C2 student with no skills
    Roadmap none = buildRoadmap(w, s, pm, 0);
    CHECK(none.steps.empty());
    Roadmap r = buildRoadmap(w, s, pm, 15);
    CHECK(r.hours <= 15);
    CHECK(r.steps.size() == 1);                       // only one 10 h resource fits in 15 h
    CHECK(r.scoreAfter > r.scoreBefore);
    Roadmap both = buildRoadmap(w, s, pm, 20);
    CHECK(both.steps.size() == 2 && both.hours == 20);
}

static void testSimulation() {
    World w = smallWorld(10);
    WeightedMatch wm;
    auto lab = w.colleges.at("C1").courses[0];
    SimOutcome o = simulateAdoption(w, "C2", lab, wm, defaultWeights());
    CHECK(o.gapAfter < o.gapBefore);
    CHECK(o.idxAfter < o.idxBefore);
}

int main() {
    testRegistryAndMatcher();
    testGraph();
    testStrategies();
    testCurriculumCaps();
    testFairnessShrinkage();
    testSensitivity();
    testRoadmap();
    testSimulation();
    std::cout << (checks - failures) << "/" << checks << " checks passed\n";
    return failures ? 1 : 0;
}
