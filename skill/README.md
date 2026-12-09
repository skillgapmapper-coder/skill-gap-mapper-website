# Curriculum-to-Industry Skill Gap Mapper with Equity Index (C++17)

Maps syllabus topics to job-role skill profiles, scores each student and each college,
ranks colleges by an Opportunity Gap Index, builds a free-resource bridge roadmap per
student, and recommends syllabus updates per department.

## Build and run
    make            # builds ./skillgap and ./run_tests   (needs g++ with C++17)
    make test       # 29 unit checks
    make run        # interactive menu on ./data
    make batch      # runs every feature and writes ./out/report.{txt,csv,html}

## Layout
    include/Common.hpp      Level enum, helpers, template rankDesc<T,KeyFn>
    include/Skill.hpp       SkillRegistry (Singleton, alias map, demand weights), TopicMatcher
    include/SkillGraph.hpp  template SkillGraph<T>: prerequisites, transitive closure, topo order
    include/Model.hpp       polymorphic Course (Theory/Lab/Elective) and Role (Software/Data/Web),
                            RoleFactory, College, Student, Resource, World
    include/Scoring.hpp     Strategy pattern: WeightedMatch, ProficiencyMatch, DemandGraphMatch
    include/Results.hpp     result records + ReportVisitor interface (Visitor pattern)
    include/Analysis.hpp    student evaluation, Opportunity Gap Index, shrinkage, sensitivity, dept report
    include/Roadmap.hpp     multiple-choice knapsack roadmap optimiser
    include/Simulator.hpp   before/after "adopt this course" simulation
    include/Report.hpp      TextReport, CsvReport, HtmlReport visitors
    include/DataLoader.hpp  CSV -> World
    include/Eval.hpp        precision/recall of TopicMatcher vs hand labels
    src/main.cpp            CLI menu and --batch mode
    tests/tests.cpp         unit tests
    data/*.csv              FICTIONAL sample data (replace with real syllabi and job descriptions)

## Step-by-step build procedure (the order I would implement it)
1. Fix the vocabulary: skills, aliases, demand weights, prerequisites (data/skills.csv, aliases.csv, prereqs.csv).
2. Common.hpp + Skill.hpp: Level enum, SkillRegistry singleton, normalisation. Test alias lookup.
3. SkillGraph.hpp: addEdge, allPrereqs, topoOrder. Test with a chain and with a cycle.
4. Model.hpp: abstract Course/Role, concrete subclasses, factory, College::coverage().
5. Scoring.hpp: write WeightedMatch first, then ProficiencyMatch, then DemandGraphMatch.
   Test each with hand-computed expected scores (see tests/tests.cpp).
6. DataLoader.hpp: load CSVs into a World; fail loudly on bad rows; warn on unknown skills.
7. Analysis.hpp: evaluateStudent, then rankColleges (index), then shrinkage, then sensitivity.
8. Roadmap.hpp: needs -> option groups -> DP -> topological ordering -> projected score.
9. Report.hpp + Results.hpp: add visitors; export formats without touching analysis code.
10. Simulator.hpp: copy the World, add a course, compare index and rank.
11. Eval.hpp + data/labeled_topics.csv: label 50+ syllabus lines by hand, report precision/recall.
12. Replace the fictional data with real syllabi (e.g. your university's CSE syllabus) and 2-3 real job descriptions.

## Key formulas
- Course delivers min(declared level, course-type cap): theory <= Working, lab <= Proficient, elective <= Awareness.
- Student profile = max(curriculum coverage, self-learned extras).
- Match = sum(weight * min(have/required, 1)) / sum(weight); DemandGraphMatch multiplies weights by market demand
  and discounts a skill by up to 50% when its direct prerequisites are weak (cascades through the graph).
- Opportunity Gap Index = 100 * sum(w_i * factor_i) / sum(w_i) over: shrunk skill gap, faculty load (min-max),
  lab shortage, placement shortfall, rural flag. Default weights 0.40/0.15/0.15/0.20/0.10.
- Shrinkage (fairness): shrunk = (n*avg + k*global) / (n + k), k = 5; colleges with n < k are flagged.
- Sensitivity: each weight +/-20%, re-rank, report maximum rank shift and top-rank changes.

## Data formats
- courses.csv topics: `skill:level;skill:level` (aliases accepted, levels 1-3)
- roles.csv requirements: `skill:level:weight;...`
- students.csv extras: `skill:level;...` (optional)
- Lines starting with # are comments.

## Limitations to state in your report
- Matching is phrase/alias based (explainable, offline) and misses paraphrases such as "containerization".
- Demand weights, role requirements and resource hours are illustrative; calibrate from real data.
- The sample colleges and students are fictional.


## Run the website (C++ backend + HTML/CSS/JavaScript frontend)

The website reuses this repository's existing `DataLoader`, scoring strategies,
student evaluation, college OGI ranking and roadmap generator. The default web
strategy is `DemandGraphMatch`; the source CSV files remain the data source.

### Windows 11 (MSYS2 UCRT64)
1. Open the UCRT64 terminal and `cd` to this project folder.
2. Build the original CLI and tests: `make`
3. Run tests: `make test`
4. Build the web server: `make web`
5. Start the website: `./skillgap_web.exe data web 8080`
6. Open `http://localhost:8080` in your browser.

### Linux
Run `make web`, then `./skillgap_web data web 8080`, and open
`http://localhost:8080`.

Keep the terminal open while using the website. Press Ctrl+C to stop it.
The server is a lightweight development server intended for local demos, not
public production hosting. It currently exposes dashboard, student list,
individual student analysis and roadmap endpoints. The current sample data
is fictional; replace it with authorised real data before drawing conclusions.


## Website upgrade (December 2026)

The web interface now includes a responsive dashboard, college OGI chart, quick insights,
student search and filters, sortable student and college tables, student skill detail reports,
CSV exports, a light/dark theme switch, and an interactive checklist for generated roadmap steps.
The website continues to use the existing C++17 backend and the same `data/*.csv` files.

The web server also URL-decodes query parameters so student names containing spaces can be
looked up correctly. The roadmap progress checklist is a browser-side convenience; it does
not change the underlying CSV records or save completion to the C++ backend.

Build and run on Windows with MSYS2 UCRT64:

```bash
make web
./skillgap_web.exe data web 8080
```

Open `http://localhost:8080`. Keep the terminal open while using the website.

## Student skill assessment (MCQ + practical)

The web dashboard includes a student assessment page with MCQ and practical task modes. It reports an overall demonstrated-knowledge score, topic-level scores, and priority review areas. Assessment results are saved in the browser's local storage on the device used to take the test. Practical responses are checked with a small transparent rule/keyword rubric; they are screening estimates and should be reviewed by an instructor. They do not replace the existing C++ role-match or Opportunity Gap Index calculations.
