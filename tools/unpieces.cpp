#include "gamefiles.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <cstring>
static Bytes rd(const std::string&p){std::ifstream f(p,std::ios::binary);return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int c,char**v){ // khd klb outprefix
 Bytes ix=rd(v[1]),d=rd(v[2]);auto W=[&](size_t a){return ix[a]|ix[a+1]<<8;};unsigned n=W(9);
 for(unsigned i=0;i<n&&48+32*i<=ix.size();i++){size_t e=16+32*i,from=W(e+20)|size_t(W(e+22))<<16,size=W(e+24),room=W(e+26)*16u;if(room>size+16)size+=(room-size)&~size_t(65535);
  if(from>=d.size())continue;size=std::min(size,d.size()-from);std::string nm((char*)&ix[e],12);for(char&x:nm)if(x==' ')x='_';
  auto u=unpack(Bytes(d.begin()+from,d.begin()+from+size));for(size_t k=0;k<u.size();k++){std::ofstream o(std::string(v[3])+nm+"."+std::to_string(k),std::ios::binary);o.write((char*)u[k].data(),u[k].size());}}
}
