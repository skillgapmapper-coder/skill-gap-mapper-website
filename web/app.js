const $ = (s) => document.querySelector(s);
const state = { students: [], ranking: [], currentPage: "overview", toastTimer: null };
const escapeHTML = (v) => String(v ?? "").replace(/[&<>"']/g, c => ({ "&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;" }[c]));
const number = (v, d=1) => Number.isFinite(Number(v)) ? Number(v).toFixed(d) : "0.0";
async function api(url) {
  const response = await fetch(url, { headers: { "Accept": "application/json" } });
  if (!response.ok) throw new Error(`Request failed (${response.status})`);
  const data = await response.json();
  if (data && data.error) throw new Error(data.error);
  return data;
}
function toast(message) {
  const el = $("#toast"); el.textContent = message; el.classList.add("show");
  clearTimeout(state.toastTimer); state.toastTimer = setTimeout(() => el.classList.remove("show"), 2600);
}
function showPage(page) {
  state.currentPage = page;
  document.querySelectorAll(".page").forEach(el => el.classList.toggle("active", el.id === page));
  document.querySelectorAll(".nav").forEach(el => el.classList.toggle("active", el.dataset.page === page));
  $("#page-title").textContent = ({overview:"Overview",students:"Students",ranking:"Equity ranking",roadmap:"Learning roadmap",assessment:"Skill assessment"})[page] || "Overview";
  $("#sidebar").classList.remove("open");
}
document.querySelectorAll(".nav").forEach(btn => btn.addEventListener("click", () => showPage(btn.dataset.page)));
document.querySelectorAll("[data-go]").forEach(btn => btn.addEventListener("click", () => showPage(btn.dataset.go)));
$("#mobile-menu").addEventListener("click", () => $("#sidebar").classList.toggle("open"));
$("#theme-toggle").addEventListener("click", () => {
  document.body.classList.toggle("theme-dark");
  $("#theme-toggle").textContent = document.body.classList.contains("theme-dark") ? "☾" : "☼";
  try { localStorage.setItem("sgm-theme", document.body.classList.contains("theme-dark") ? "dark" : "light"); } catch (_) {}
});
try { if (localStorage.getItem("sgm-theme") === "dark") { document.body.classList.add("theme-dark"); $("#theme-toggle").textContent = "☾"; } } catch (_) {}

function renderOverview(d) {
  $("#m-students").textContent = d.students ?? 0;
  $("#m-colleges").textContent = d.colleges ?? 0;
  $("#m-match").textContent = `${number(d.avgMatch)}%`;
  $("#m-priority").textContent = d.topCollege || "Not available";
  const rows = (d.ranking || []).slice(0,6);
  const max = Math.max(1, ...rows.map(r => Number(r.ogi) || 0));
  $("#overview-ranking").innerHTML = rows.length ? rows.map(r => `
    <div class="rank-chart-row">
      <div class="rank-chart-name" title="${escapeHTML(r.name)}">${escapeHTML(r.name)}</div>
      <div class="rank-track"><i style="width:${Math.max(2,Number(r.ogi)/max*100)}%"></i></div>
      <div class="rank-chart-value">${number(r.ogi,2)}</div>
    </div>`).join("") : '<div class="loading">No college ranking data available.</div>';
  const top = rows[0], lowConfidence = (d.ranking || []).filter(r => r.lowConfidence).length;
  const averageGap = rows.length ? rows.reduce((sum,r)=>sum+Number(r.avgGap||0),0)/rows.length : 0;
  $("#quick-insights").innerHTML = `
    <div class="insight-item"><span class="insight-bullet">↗</span><div><b>Priority institution</b><p>${top ? `${escapeHTML(top.name)} has the highest OGI (${number(top.ogi,2)}).` : "No priority result is available yet."}</p></div></div>
    <div class="insight-item"><span class="insight-bullet">◎</span><div><b>Average gap in visible ranking</b><p>${number(averageGap)}% average gap across the displayed college ranking.</p></div></div>
    <div class="insight-item"><span class="insight-bullet">!</span><div><b>Sample confidence</b><p>${lowConfidence} college${lowConfidence===1?" is":"s are"} flagged for low sample confidence.</p></div></div>`;
}
function populateFilters() {
  const colleges = [...new Set(state.students.map(s=>s.college).filter(Boolean))].sort();
  const roles = [...new Set(state.students.map(s=>s.role).filter(Boolean))].sort();
  $("#college-filter").innerHTML = '<option value="">All colleges</option>' + colleges.map(x=>`<option value="${escapeHTML(x)}">${escapeHTML(x)}</option>`).join("");
  $("#role-filter").innerHTML = '<option value="">All target roles</option>' + roles.map(x=>`<option value="${escapeHTML(x)}">${escapeHTML(x)}</option>`).join("");
  $("#roadmap-student").innerHTML = state.students.map(s=>`<option value="${escapeHTML(s.name)}">${escapeHTML(s.name)} — ${escapeHTML(s.college)}</option>`).join("");
  $("#assessment-student").innerHTML = '<option value="">Choose a student</option>' + state.students.map(s=>`<option value="${escapeHTML(s.name)}">${escapeHTML(s.name)} — ${escapeHTML(s.college)}</option>`).join("");
}
function filteredStudents() {
  const q = $("#student-search").value.trim().toLowerCase(), college = $("#college-filter").value, role = $("#role-filter").value;
  let rows = state.students.filter(s => `${s.name} ${s.college} ${s.role}`.toLowerCase().includes(q) && (!college || s.college===college) && (!role || s.role===role));
  const sort = $("#student-sort").value;
  rows.sort((a,b)=> sort==="score-desc" ? b.score-a.score : sort==="score-asc" ? a.score-b.score : sort==="gap-desc" ? b.gap-a.gap : String(a.name).localeCompare(String(b.name)));
  return rows;
}
function renderStudents() {
  const rows = filteredStudents();
  $("#student-count").textContent = `Showing ${rows.length} of ${state.students.length} students`;
  $("#students-table").innerHTML = rows.length ? rows.map(s=>`<tr>
    <td>${escapeHTML(s.name)}</td><td>${escapeHTML(s.college)}</td><td>${escapeHTML(s.role)}</td>
    <td class="score">${number(s.score)}%</td><td class="gap">${number(s.gap)}%</td>
    <td><button class="small-btn" data-student="${escapeHTML(s.name)}">View report</button></td></tr>`).join("") : '<tr><td colspan="6" class="empty-cell">No students match these filters.</td></tr>';
}
$("#students-table").addEventListener("click", e => {
  const btn=e.target.closest("[data-student]"); if(btn) studentDetail(btn.dataset.student);
});
async function studentDetail(name) {
  const panel=$("#student-detail"); panel.classList.remove("hidden"); panel.innerHTML='<div class="loading">Loading student report…</div>';
  try {
    const s=await api(`/api/student?name=${encodeURIComponent(name)}`);
    const skills=s.skills||[];
    panel.innerHTML=`<div class="detail-header"><div><h3>${escapeHTML(s.name)} · ${escapeHTML(s.college)}</h3><p>${escapeHTML(s.role)} · Individual role readiness report</p></div><button class="small-btn" id="close-detail">Close ✕</button></div>
      <div class="detail-stats"><div class="detail-stat"><small>ROLE MATCH</small><b class="score">${number(s.score)}%</b></div><div class="detail-stat"><small>SKILL GAP</small><b class="gap">${number(s.gap)}%</b></div><div class="detail-stat"><small>SKILLS REVIEWED</small><b>${skills.length}</b></div></div>
      <h4>Skill coverage against target role</h4><div class="skill-list">${skills.map(x=>`<div class="skill-line"><b>${escapeHTML(x.skill)}</b><span>Level ${escapeHTML(x.level)} / ${escapeHTML(x.required)}</span><div class="skill-meter"><i style="width:${Math.max(0,Math.min(100,Number(x.coverage)||0))}%"></i></div><strong>${number(x.coverage,0)}%</strong></div>`).join("") || '<p class="loading">No skill details available.</p>'}</div>`;
    $("#close-detail").addEventListener("click",()=>panel.classList.add("hidden"));
    panel.scrollIntoView({behavior:"smooth",block:"nearest"});
  } catch(e) { panel.innerHTML=`<p class="error">${escapeHTML(e.message)}</p>`; }
}
["student-search","college-filter","role-filter","student-sort"].forEach(id=>$("#"+id).addEventListener(id==="student-search"?"input":"change",renderStudents));

function renderRanking() {
  const q=$("#ranking-search").value.trim().toLowerCase();
  const sort=$("#ranking-sort").value;
  let rows=state.ranking.filter(r=>String(r.name).toLowerCase().includes(q));
  rows.sort((a,b)=>sort==="ogi-desc"?b.ogi-a.ogi:sort==="ogi-asc"?a.ogi-b.ogi:sort==="gap-desc"?b.avgGap-a.avgGap:a.rank-b.rank);
  $("#ranking-table").innerHTML=rows.length?rows.map(r=>`<tr><td><b>#${r.rank}</b></td><td>${escapeHTML(r.name)}</td><td>${r.students}</td><td class="gap">${number(r.avgGap)}%</td><td><b>${number(r.ogi,2)}</b></td><td><span class="tag ${r.lowConfidence?"low":""}">${r.lowConfidence?"Low confidence":"Adequate sample"}</span></td></tr>`).join(""):'<tr><td colspan="6" class="empty-cell">No colleges match your search.</td></tr>';
}
$("#ranking-search").addEventListener("input",renderRanking);
$("#ranking-sort").addEventListener("change",renderRanking);

function downloadCSV(filename, rows) {
  if (!rows.length) { toast("There is no data to export."); return; }
  const csv = rows.map(row=>row.map(value=>`"${String(value??"").replace(/"/g,'""')}"`).join(",")).join("\r\n");
  const blob=new Blob(["\ufeff"+csv],{type:"text/csv;charset=utf-8"});
  const url=URL.createObjectURL(blob),a=document.createElement("a");a.href=url;a.download=filename;document.body.appendChild(a);a.click();a.remove();URL.revokeObjectURL(url);
  toast("CSV report downloaded.");
}
$("#export-students").addEventListener("click",()=>downloadCSV("skill-gap-students.csv",[["Student","College","Target role","Match score (%)","Skill gap (%)"],...filteredStudents().map(s=>[s.name,s.college,s.role,number(s.score),number(s.gap)])]));
$("#export-ranking").addEventListener("click",()=>downloadCSV("college-equity-ranking.csv",[["Rank","College","Students","Average gap (%)","Opportunity Gap Index","Confidence"],...state.ranking.map(r=>[r.rank,r.name,r.students,number(r.avgGap),number(r.ogi,2),r.lowConfidence?"Low confidence":"Adequate sample"])]));

function renderRoadmap(r) {
  const steps=r.steps||[];
  $("#roadmap-result").innerHTML=`<article class="panel"><div class="roadmap-result-head"><div><span class="eyebrow">GENERATED BY C++ ROADMAP OPTIMISER</span><h3>${escapeHTML(r.name)} · Learning plan</h3><p>Projected role match: <b class="score">${number(r.before)}%</b> → <b class="score">${number(r.after)}%</b> · ${r.hours} learning hours</p></div><span class="tag">${steps.length} learning steps</span></div>
    <div class="progress-wrap"><i id="roadmap-progress"></i></div><div class="table-meta"><span id="roadmap-progress-label">0 of ${steps.length} steps completed</span><span>Tick steps as you complete them</span></div>
    ${steps.length?steps.map((x,i)=>`<div class="roadmap-step"><input class="step-check" type="checkbox" data-step="${i}" aria-label="Mark ${escapeHTML(x.skill)} complete"><div><b>${i+1}. ${escapeHTML(x.skill)}</b><small>${escapeHTML(x.title)} · ${escapeHTML(x.from)} → ${escapeHTML(x.to)}</small></div><span class="step-hours">${x.hours} hrs</span></div>`).join(""):'<p class="loading">No learning steps fit this budget. Try increasing the time budget.</p>'}</article>`;
  const update=()=>{const checks=[...document.querySelectorAll(".step-check")],done=checks.filter(x=>x.checked).length,pct=checks.length?done/checks.length*100:0;$("#roadmap-progress").style.width=pct+"%";$("#roadmap-progress-label").textContent=`${done} of ${checks.length} steps completed`;};
  document.querySelectorAll(".step-check").forEach(x=>x.addEventListener("change",update));update();
}
$("#make-roadmap").addEventListener("click",async()=>{
  const name=$("#roadmap-student").value,budget=Math.max(1,Math.min(500,Number($("#budget").value)||80));
  if(!name){toast("Please select a student.");return;}
  $("#roadmap-result").innerHTML='<div class="panel loading">Building your personalised roadmap…</div>';
  try{const r=await api(`/api/roadmap?name=${encodeURIComponent(name)}&budget=${budget}`);renderRoadmap(r);}
  catch(e){$("#roadmap-result").innerHTML=`<div class="panel error">${escapeHTML(e.message)}</div>`;}
});

const assessmentBank = {
  general: [
    {skill:"Programming fundamentals",q:"Which control structure repeats a block while a condition remains true?",opts:["if statement","while loop","switch statement","return statement"],a:1,why:"A while loop repeats while its condition evaluates to true."},
    {skill:"Problem solving",q:"What is the main purpose of testing a program with boundary values?",opts:["Improve screen design","Check behaviour at input limits","Reduce source-code length","Change the programming language"],a:1,why:"Boundary tests check values at and around the limits of valid input."},
    {skill:"Databases",q:"Which SQL clause filters rows before grouping?",opts:["ORDER BY","HAVING","WHERE","GROUP BY"],a:2,why:"WHERE filters individual rows before GROUP BY; HAVING filters groups."},
    {skill:"Data structures",q:"Which data structure follows Last-In, First-Out?",opts:["Queue","Stack","Tree","Graph"],a:1,why:"A stack removes the most recently inserted item first."},
    {skill:"Software quality",q:"What does a unit test usually verify?",opts:["A small isolated unit of code","The entire production network","Only the user interface colours","The project budget"],a:0,why:"Unit tests check a small function or component in isolation."}
  ],
  practical: [
    {skill:"Programming fundamentals",q:"Write a short C++, Python, or pseudocode loop that prints the numbers 1 through 5. Include the loop and print/output statement.",checks:[/(for|while)/i,/print|cout|output/i,/[1-5]/],guide:"A loop, an output statement, and a range covering 1 to 5 are expected."},
    {skill:"Databases",q:"Write an SQL query that returns the name column from a Students table for rows where the college column equals 'Hillview'.",checks:[/select\s+name/i,/from\s+students/i,/where\s+college/i,/hillview/i],guide:"Include SELECT name, FROM Students, and a WHERE condition for Hillview."},
    {skill:"Problem solving",q:"A list contains [4, 2, 7, 1]. Write the final list after sorting it in ascending order.",checks:[/1\s*[,\s]\s*2\s*[,\s]\s*4\s*[,\s]\s*7/],guide:"The output must contain all four values in increasing order."}
  ]
};
let activeAssessment = null;
function startAssessment(){
  const name=$("#assessment-student").value, mode=$("#assessment-mode").value;
  if(!name){toast("Please select a student first.");return;}
  const student=state.students.find(s=>s.name===name);
  activeAssessment={name,student,mode,answers:{},started:Date.now()};
  const items=[];
  if(mode!=="practical") assessmentBank.general.forEach((q,i)=>items.push({...q,type:"mcq",id:`m${i}`}));
  if(mode!=="mcq") assessmentBank.practical.forEach((q,i)=>items.push({...q,type:"practical",id:`p${i}`}));
  activeAssessment.items=items;
  $("#assessment-result").innerHTML="";
  $("#assessment-workspace").innerHTML=`<div class="panel assessment-paper"><div class="assessment-heading"><div><span class="eyebrow">ASSESSMENT IN PROGRESS</span><h3>${escapeHTML(name)}</h3><p>${escapeHTML(student?.role||"Selected target role")} · ${items.length} tasks</p></div><span class="tag">${mode==="both"?"MCQ + Practical":mode==="mcq"?"MCQ":"Practical"}</span></div>
    ${items.map((q,i)=>q.type==="mcq"?`<article class="assessment-question"><div class="question-meta">QUESTION ${i+1} · ${escapeHTML(q.skill)} · MCQ</div><h4>${escapeHTML(q.q)}</h4><div class="assessment-options">${q.opts.map((o,j)=>`<label><input type="radio" name="${q.id}" value="${j}"><span>${String.fromCharCode(65+j)}. ${escapeHTML(o)}</span></label>`).join("")}</div></article>`:`<article class="assessment-question"><div class="question-meta">QUESTION ${i+1} · ${escapeHTML(q.skill)} · PRACTICAL</div><h4>${escapeHTML(q.q)}</h4><textarea id="answer-${q.id}" rows="4" placeholder="Write your answer here..."></textarea><small class="rubric-note">${escapeHTML(q.guide)}</small></article>`).join("")}
    <button class="primary-btn" id="submit-assessment">Submit assessment and calculate gaps →</button></div>`;
  $("#submit-assessment").addEventListener("click",submitAssessment);
  $("#assessment-workspace").scrollIntoView({behavior:"smooth",block:"start"});
}
function submitAssessment(){
  if(!activeAssessment)return;
  const breakdown={};let earned=0,total=0,answered=0;
  activeAssessment.items.forEach(q=>{
    let score=0,feedback="";
    if(q.type==="mcq"){
      const selected=document.querySelector(`input[name="${q.id}"]:checked`);
      if(selected){answered++;if(Number(selected.value)===q.a){score=1;feedback=q.why;}else feedback=`Review this topic. ${q.why}`;}
      else feedback="Not answered.";
      total++;
    }else{
      const answer=$(`#answer-${q.id}`).value.trim();if(answer)answered++;
      const passed=q.checks.filter(rx=>rx.test(answer)).length;
      score=passed/q.checks.length;feedback=answer?`${passed} of ${q.checks.length} rubric checks met. ${q.guide}`:"Not answered.";
      total++;
    }
    if(!breakdown[q.skill])breakdown[q.skill]={earned:0,total:0,items:[]};
    breakdown[q.skill].earned+=score;breakdown[q.skill].total+=1;breakdown[q.skill].items.push({score,feedback});
    earned+=score;
  });
  const pct=Math.round(earned/Math.max(1,total)*100), gaps=Object.entries(breakdown).map(([skill,v])=>({skill,score:Math.round(v.earned/v.total*100)})).sort((a,b)=>a.score-b.score);
  const weak=gaps.filter(x=>x.score<70);
  const result={name:activeAssessment.name,role:activeAssessment.student?.role||"Not specified",pct,answered,total,gaps,weak,breakdown,completed:new Date().toLocaleString()};
  try{const saved=JSON.parse(localStorage.getItem("sgm-assessment-results")||"{}");saved[result.name]=result;localStorage.setItem("sgm-assessment-results",JSON.stringify(saved));}catch(_){ }
  $("#assessment-workspace").innerHTML=`<div class="panel"><h3>Assessment submitted</h3><p>Your score and skill gaps are calculated below.</p></div>`;
  $("#assessment-result").innerHTML=`<div class="panel assessment-report"><div class="assessment-heading"><div><span class="eyebrow">ASSESSMENT REPORT</span><h3>${escapeHTML(result.name)} · ${escapeHTML(result.role)}</h3><p>Completed ${escapeHTML(result.completed)} · ${answered}/${total} tasks attempted</p></div><div class="assessment-score"><b>${pct}%</b><small>Demonstrated knowledge</small></div></div>
    <div class="assessment-bar"><i style="width:${pct}%"></i></div><h4>Skill-by-skill results</h4><div class="assessment-breakdown">${gaps.map(g=>`<div class="assessment-skill"><div><b>${escapeHTML(g.skill)}</b><strong class="${g.score>=70?"score":"gap"}">${g.score}%</strong></div><div class="skill-meter"><i style="width:${g.score}%"></i></div><small>${g.score>=80?"Strong demonstrated understanding":g.score>=60?"Developing — revise key concepts":"Priority gap — focused practice recommended"}</small></div>`).join("")}</div>
    <div class="assessment-gap-list"><h4>Priority learning gaps</h4>${weak.length?`<ul>${weak.map(g=>`<li><b>${escapeHTML(g.skill)}</b> — ${g.score}%</li>`).join("")}</ul>`:"No topic fell below the 70% review threshold in this assessment."}</div>
    <p class="assessment-disclaimer">This is a short screening assessment, not a validated certification or a direct measurement of job readiness. Practical answers use automated rubric checks; review the submitted work manually.</p>
    <button class="outline-btn" id="print-assessment">Print / Save report</button> <button class="small-btn" id="retake-assessment">Retake assessment</button></div>`;
  $("#print-assessment").addEventListener("click",()=>window.print());
  $("#retake-assessment").addEventListener("click",startAssessment);
  $("#assessment-result").scrollIntoView({behavior:"smooth",block:"start"});
  activeAssessment=null;
}
$("#start-assessment").addEventListener("click",startAssessment);

async function loadData() {
  $("#refresh-btn").disabled=true;$("#refresh-btn").textContent="↻ Loading…";
  try {
    const [dashboard,students]=await Promise.all([api("/api/dashboard"),api("/api/students")]);
    state.students=students;state.ranking=dashboard.ranking||[];
    renderOverview(dashboard);populateFilters();renderStudents();renderRanking();
    toast("Project data refreshed successfully.");
  } catch(e) {
    ["overview-ranking","quick-insights"].forEach(id=>$("#"+id).innerHTML=`<div class="loading">Could not connect to C++ backend. Start skillgap_web.exe and refresh. (${escapeHTML(e.message)})</div>`);
    $("#students-table").innerHTML='<tr><td colspan="6" class="empty-cell">Backend unavailable. Start the C++ web server and refresh.</td></tr>';
    toast("Could not load data. Check that the C++ server is running.");
  } finally {$("#refresh-btn").disabled=false;$("#refresh-btn").textContent="↻ Refresh data";}
}
$("#refresh-btn").addEventListener("click",loadData);
loadData();
