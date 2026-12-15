#!/usr/bin/env bash
# تطابق مفكّك Fx بين C++ (rin_indsin_fx.h) وجافاسكربت (assets/indsin-fx.js) على نفس القائمة. الاستعمال: bash tests/indsin_fx/parity.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; T="$(mktemp -d)"
cat > "$T/d.cpp" <<'CPP'
#include "indsin/rin_indsin_fx.h"
#include <iostream>
#include <fstream>
using namespace indsin;
int main(int, char** argv){
  fx::Env env; fx::Pairs card={{"padding","16"},{"radius","20"}};
  std::map<std::string,std::string> vars={{"brand","#6C5CE7"},{"k","danger"}};
  std::map<std::string,fx::Macro> macros; macros["chip"]={{"c"},"px12 py6 pill bg:$c/25 fg:$c+30"}; macros["badge"]={{"a","b"},"bg:$a fg:$b r6"}; macros["tag"]={{"c"},"bg:$c/20"};
  env.look=[&](const std::string&n)->const fx::Pairs*{return n=="card"?&card:nullptr;};
  env.macro=[&](const std::string&n)->const fx::Macro*{auto i=macros.find(n);return i==macros.end()?nullptr:&i->second;};
  env.var=[&](const std::string&n)->const std::string*{auto i=vars.find(n);return i==vars.end()?nullptr:&i->second;};
  std::ifstream f(argv[1]); std::string line;
  while(std::getline(f,line)){ if(line.empty())continue; fx::Pairs o; std::string err;
    if(!fx::expand(line,env,o,err)){ std::cout<<line<<" => ERR "<<err<<"\n"; continue;}
    fx::finalize("card",o); std::cout<<line<<" =>"; for(auto&p:o) std::cout<<" "<<p.first<<"="<<p.second; std::cout<<"\n"; }
}
CPP
cat > "$T/d.js" <<'JS'
const fs=require('fs'); const FX=new Function(fs.readFileSync(process.argv[2],'utf8')+';return FX;')();
const env={styles:{card:[["padding","16"],["radius","20"]]},vars:{brand:"#6C5CE7",k:"danger"},macros:{chip:{params:["c"],body:"px12 py6 pill bg:$c/25 fg:$c+30"},badge:{params:["a","b"],body:"bg:$a fg:$b r6"},tag:{params:["c"],body:"bg:$c/20"}}};
for(const line of fs.readFileSync(process.argv[3],'utf8').split('\n')){ if(!line)continue; const r=FX.expand(line,env); if(r.err){console.log(line+' => ERR '+r.err);continue;} const p=FX.finalize('card',r.pairs); console.log(line+' =>'+p.map(x=>' '+x[0]+'='+x[1]).join('')); }
JS
g++ -std=c++17 -I "$ROOT/app/src/main/cpp" "$T/d.cpp" -o "$T/d"
S="$ROOT/tests/indsin_fx/parity_specs.txt"
"$T/d" "$S" > "$T/c.out"; node "$T/d.js" "$ROOT/assets/indsin-fx.js" "$S" > "$T/j.out"
diff "$T/c.out" "$T/j.out" && echo "OK parity ($(wc -l < "$T/c.out") specs)"
