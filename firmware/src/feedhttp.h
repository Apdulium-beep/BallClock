#pragma once
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cctype>
// Bounded incremental HTTP/1.x decoder. No gzip, redirects or unlimited bodies.
// Each call consumes ONE byte, so network work can be budgeted per clock frame.
class FeedHttp {
 char *body;size_t capacity,used=0,lineUsed=0,headers=0;char line[384]={};
 void *context=nullptr;bool (*sink)(void*,char)=nullptr;
 enum State { STATUS,HEADER,FIXED,CLOSE_BODY,CHUNK_SIZE,CHUNK_BODY,CHUNK_CR,CHUNK_LF,TRAILER,DONE,FAILED } state=STATUS;
 size_t remaining=0;long length=-1;bool chunked=false;
 bool append(char c){if(used>=capacity||c==0){state=FAILED;return false;}if(body){body[used++]=c;body[used]=0;}else{if(!sink(context,c)){state=FAILED;return false;}++used;}return true;}
 bool number(const char *s,int base,size_t &value){if(!*s||*s=='-'||*s=='+'||isspace(static_cast<unsigned char>(*s)))return false;char *e=nullptr;unsigned long n=strtoul(s,&e,base);if(*e||n>capacity)return false;value=n;return true;}
 void parseLine(){
  if(state==STATUS){int status=0;if(sscanf(line,"HTTP/1.%*d %d",&status)!=1||status!=200){state=FAILED;return;}state=HEADER;}
  else if(state==HEADER){
   if(!lineUsed){state=chunked?CHUNK_SIZE:(length>=0?FIXED:CLOSE_BODY);remaining=length>=0?size_t(length):0;if(state==FIXED&&!remaining)state=DONE;return;}
   char *sep=strchr(line,':');if(!sep){state=FAILED;return;}*sep++=0;for(char *p=line;*p;++p)*p=tolower(static_cast<unsigned char>(*p));while(*sep==' '||*sep=='\t')++sep;
   if(!strcmp(line,"content-length")){size_t n;if(!number(sep,10,n)||(length>=0&&size_t(length)!=n)){state=FAILED;return;}length=n;}
   else if(!strcmp(line,"transfer-encoding")){if(strcmp(sep,"chunked")){state=FAILED;return;}chunked=true;}
   else if(!strcmp(line,"content-encoding")&&strcmp(sep,"identity"))state=FAILED;
  }else if(state==CHUNK_SIZE){char *extension=strchr(line,';');if(extension)*extension=0;if(!number(line,16,remaining)||remaining>capacity-used){state=FAILED;return;}state=remaining?CHUNK_BODY:TRAILER;}
  else if(state==TRAILER&&!lineUsed)state=DONE;
 }
public:
 FeedHttp(char *output,size_t cap):body(output),capacity(cap){body[0]=0;}
 FeedHttp(void *target,bool (*write)(void*,char),size_t cap):body(nullptr),capacity(cap),context(target),sink(write){}
 void push(char c){
  if(state==DONE||state==FAILED)return;
  if(state==FIXED||state==CLOSE_BODY||state==CHUNK_BODY){if(!append(c))return;if(state!=CLOSE_BODY&&!--remaining)state=state==FIXED?DONE:CHUNK_CR;return;}
  if(state==CHUNK_CR){state=c=='\r'?CHUNK_LF:FAILED;return;}if(state==CHUNK_LF){state=c=='\n'?CHUNK_SIZE:FAILED;return;}
  if(++headers>4096){state=FAILED;return;}
  if(c=='\n'){if(!lineUsed||line[lineUsed-1]!='\r'){state=FAILED;return;}line[--lineUsed]=0;parseLine();lineUsed=0;return;}
  if(lineUsed+1>=sizeof(line)||c==0){state=FAILED;return;}line[lineUsed++]=c;line[lineUsed]=0;
 }
 void close(){if(state==CLOSE_BODY)state=DONE;else if(state!=DONE)state=FAILED;}
 bool done()const{return state==DONE;}bool failed()const{return state==FAILED;}
 size_t size()const{return used;}
};
