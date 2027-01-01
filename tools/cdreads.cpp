// reads FOLDER: for each program of a map: PLACE WIDTH of everything the tables name; for lists: L PLACE
#include "maps.h"
#include "routines.h"
#include "puzzles.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <string>
#include <filesystem>
using namespace rules;
static std::uint8_t code[65536+64];
int main(int,char**v){
 for(auto&e:std::filesystem::directory_iterator(v[1])){std::string n=e.path().filename();auto m=n.find("_MAP");if(m==std::string::npos||n.find(".SPG.0")==std::string::npos)continue;
  int map=std::stoi(n.substr(m+4,2));std::ifstream f(e.path(),std::ios::binary);std::vector<char>b(std::istreambuf_iterator<char>(f),{});std::fill(std::begin(code),std::end(code),0);std::copy(b.begin(),b.end(),(char*)code+live::MapCode);
  u32 h=2166136261u;for(unsigned i=0;i<live::MapCodeSize;i++)h=(h^code[live::MapCode+i])*16777619u;
  auto rs=mapRoutinesOf(u8(map),h);printf("MAP %s %d\n",n.c_str(),int(rs.size()));
  auto w=[&](u16 a){return u16(code[a]|code[a+1]<<8);};
  auto N=[&](u16 a,const char*why){printf("N %d %s\n",a,why);u16 x=w(a);if(x>=live::MapCode&&x<live::MapCode+4096)printf("L %d %s\n",x,why);};
  for(int i=0;i<14;i++)printf("N %d table\nN %d table\n",live::MapCode+3*i,live::MapCode+3*i+1);
  for(auto&r:rs){printf("E %d %s\n",r.entry,r.puzzle?nameOf(*r.puzzle):"event");if(r.stop){printf("S %d stop\n",r.stop);N(u16(r.stop+7),"chooser");}
   if(r.puzzle){for(u16 a:numbersOf(r))N(a,nameOf(*r.puzzle));}else for(u16 a:r.at)if(a)N(a,"event");}
  for(auto&t:touchListsOf(u8(map))){printf("E %d touch\n",t.entry);for(auto&s:t.squares){if(s.square)N(s.square,"square");if(s.puzzle){for(u16 a:numbersAt(s.at[0],s.at[1]))N(a,nameOf(*s.puzzle));}else for(u16 a:s.at)if(a)N(a,"touch");}}
 }}
