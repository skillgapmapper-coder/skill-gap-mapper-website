
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
using Socket = SOCKET;
#define CLOSESOCK closesocket
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
using Socket = int;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define CLOSESOCK close
#endif

#include "Analysis.hpp"
#include "DataLoader.hpp"
#include "Roadmap.hpp"

namespace fs = std::filesystem;

static std::string esc(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break; case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break; case '\r': break; case '\t': o += "\\t"; break;
            default: if (c < 32) { } else o += static_cast<char>(c);
        }
    }
    return o;
}
static std::string json(const std::string& s) { return "\"" + esc(s) + "\""; }
static std::string number(double n) { std::ostringstream o; o.setf(std::ios::fixed); o.precision(2); o << n; return o.str(); }
static std::string urlDecode(const std::string& value) {
    std::string out;
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            char hex[3] = { value[i + 1], value[i + 2], '\0' };
            char* end = nullptr;
            long decoded = std::strtol(hex, &end, 16);
            if (end && *end == '\0') { out += static_cast<char>(decoded); i += 2; continue; }
        }
        out += value[i] == '+' ? ' ' : value[i];
    }
    return out;
}
static std::string param(const std::string& path, const std::string& key) {
    auto q = path.find('?'); if (q == std::string::npos) return "";
    std::string query = path.substr(q + 1);
    std::stringstream ss(query); std::string item;
    while (std::getline(ss, item, '&')) {
        auto p = item.find('=');
        if (p != std::string::npos && urlDecode(item.substr(0,p)) == key) return urlDecode(item.substr(p+1));
    }
    return "";
}
static std::string readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary); if (!f) return "";
    std::ostringstream s; s << f.rdbuf(); return s.str();
}
static std::string dashboard(const World& w, const IScoringStrategy& st) {
    double sum=0; for (const auto& s:w.students) sum += evaluateStudent(w,s,st).score;
    auto rank=rankColleges(w,computeGapStats(w,st),defaultWeights());
    std::ostringstream o;
    o << "{\"students\":"<<w.students.size()<<",\"colleges\":"<<w.colleges.size()
      <<",\"avgMatch\":"<<number(w.students.empty()?0:sum/w.students.size())
      <<",\"topCollege\":"<<json(rank.empty()?"":rank.front().name)
      <<",\"ranking\":[";
    for(size_t i=0;i<rank.size();++i){if(i)o<<",";const auto&r=rank[i];
      o<<"{\"rank\":"<<r.rank<<",\"id\":"<<json(r.id)<<",\"name\":"<<json(r.name)
       <<",\"students\":"<<r.n<<",\"avgGap\":"<<number(r.avgGap)<<",\"ogi\":"<<number(r.index)
       <<",\"lowConfidence\":"<<(r.lowConfidence?"true":"false")<<"}";}
    o<<"]}"; return o.str();
}
static std::string studentsJson(const World& w,const IScoringStrategy& st) {
    std::ostringstream o;o<<"[";
    for(size_t i=0;i<w.students.size();++i){if(i)o<<",";const auto&s=w.students[i];auto r=evaluateStudent(w,s,st);
      o<<"{\"name\":"<<json(s.name)<<",\"collegeId\":"<<json(s.collegeId)<<",\"college\":"<<json(w.colleges.at(s.collegeId).name)
       <<",\"role\":"<<json(s.targetRole)<<",\"score\":"<<number(r.score)<<",\"gap\":"<<number(100-r.score)<<"}";}
    o<<"]";return o.str();
}
static std::string studentDetail(const World&w,const IScoringStrategy&st,const std::string&name) {
    for(const auto&s:w.students) if(s.name==name){auto r=evaluateStudent(w,s,st);std::ostringstream o;
      o<<"{\"name\":"<<json(s.name)<<",\"college\":"<<json(w.colleges.at(s.collegeId).name)<<",\"role\":"<<json(s.targetRole)
       <<",\"score\":"<<number(r.score)<<",\"gap\":"<<number(100-r.score)<<",\"skills\":[";
      size_t i=0;for(const auto&[skill,req]:w.roles.at(s.targetRole)->requirements()){if(i++)o<<",";int have=lv(levelOf(r.have,skill));
        o<<"{\"skill\":"<<json(skill)<<",\"level\":"<<have<<",\"required\":"<<lv(req.level)
         <<",\"coverage\":"<<number(100.0*std::min(1.0,double(have)/std::max(1,lv(req.level))))<<"}";}
      o<<"]}";return o.str();}
    return "{\"error\":\"Student not found\"}";
}
static std::string roadmapJson(const World&w,const IScoringStrategy&st,const std::string&name,int budget) {
    for(const auto&s:w.students) if(s.name==name){auto r=buildRoadmap(w,s,st,budget);std::ostringstream o;
      o<<"{\"name\":"<<json(s.name)<<",\"before\":"<<number(r.scoreBefore)<<",\"after\":"<<number(r.scoreAfter)
       <<",\"hours\":"<<r.hours<<",\"steps\":[";
      for(size_t i=0;i<r.steps.size();++i){if(i)o<<",";const auto&x=r.steps[i];
        o<<"{\"skill\":"<<json(x.res.skill)<<",\"title\":"<<json(x.res.title)<<",\"hours\":"<<x.res.hours
         <<",\"from\":"<<json(levelName(x.from))<<",\"to\":"<<json(levelName(x.to))<<"}";}
      o<<"]}";return o.str();}
    return "{\"error\":\"Student not found\"}";
}
static std::string response(const World&w,const IScoringStrategy&st,const std::string&path,const std::string&webDir) {
    if(path.rfind("/api/dashboard",0)==0)return dashboard(w,st);
    if(path.rfind("/api/students",0)==0)return studentsJson(w,st);
    if(path.rfind("/api/student?",0)==0)return studentDetail(w,st,param(path,"name"));
    if(path.rfind("/api/roadmap?",0)==0){int b=80;try{if(!param(path,"budget").empty())b=std::stoi(param(path,"budget"));}catch(...){}return roadmapJson(w,st,param(path,"name"),std::max(1,std::min(500,b)));}
    std::string file="index.html";
    if(path=="/"||path=="/index.html")file="index.html";
    else if(path=="/app.js")file="app.js";
    else if(path=="/style.css")file="style.css";
    std::string body=readFile(webDir+"/"+file);
    if(body.empty())return "Not found";
    return body;
}
int main(int argc,char**argv){
    const std::string dataDir=argc>1?argv[1]:"data";
    const std::string webDir=argc>2?argv[2]:"web";
    int port=8080;if(argc>3)port=std::atoi(argv[3]);
#ifdef _WIN32
    WSADATA wd;if(WSAStartup(MAKEWORD(2,2),&wd)!=0){std::cerr<<"Winsock init failed\n";return 1;}
#endif
    try{
      World world=DataLoader::load(dataDir);DemandGraphMatch strategy;
      Socket server=socket(AF_INET,SOCK_STREAM,0);if(server==INVALID_SOCKET){std::cerr<<"Socket failed\n";return 1;}
      int yes=1;
#ifdef _WIN32
      setsockopt(server,SOL_SOCKET,SO_REUSEADDR,reinterpret_cast<const char*>(&yes),sizeof(yes));
#else
      setsockopt(server,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
#endif
      sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_ANY);addr.sin_port=htons(static_cast<unsigned short>(port));
      if(bind(server,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==SOCKET_ERROR||listen(server,16)==SOCKET_ERROR){std::cerr<<"Could not bind port "<<port<<"\n";return 1;}
      std::cout<<"Skill Gap Mapper website: http://localhost:"<<port<<"\n";
      for(;;){Socket client=accept(server,nullptr,nullptr);if(client==INVALID_SOCKET)continue;
        char buf[8192]={0};
#ifdef _WIN32
        int n=recv(client,buf,sizeof(buf)-1,0);
#else
        ssize_t n=recv(client,buf,sizeof(buf)-1,0);
#endif
        std::string req=n>0?std::string(buf,static_cast<size_t>(n)):"";auto e=req.find("\r\n");std::string first=req.substr(0,e);
        std::stringstream ss(first);std::string method,path;ss>>method>>path;
        std::string body=response(world,strategy,path,webDir);
        bool api=path.rfind("/api/",0)==0;bool missing=body=="Not found";
        std::string type=api?"application/json":(path=="/app.js"?"application/javascript":(path=="/style.css"?"text/css":"text/html; charset=utf-8"));
        std::string status=missing?"404 Not Found":"200 OK";
        std::ostringstream h;h<<"HTTP/1.1 "<<status<<"\r\nContent-Type: "<<type<<"\r\nContent-Length: "<<body.size()
          <<"\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n";
        std::string out=h.str()+body;
#ifdef _WIN32
        send(client,out.c_str(),static_cast<int>(out.size()),0);
#else
        send(client,out.c_str(),out.size(),0);
#endif
        CLOSESOCK(client);
      }
      CLOSESOCK(server);
    }catch(const std::exception&e){std::cerr<<"Startup error: "<<e.what()<<"\n";return 1;}
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
