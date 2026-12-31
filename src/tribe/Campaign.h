#pragma once
#include "Village.h"

namespace village {
// The same byte stream functions are used by GA's ModAPI strategy and the
// x86 file test. Do not retain the serializer or its streams beyond the call.
static_assert(sizeof(SaveHeader)==16 && sizeof(Person)==64 && sizeof(Partner)==20,
              "Update the save schema before changing its layout");
static_assert(sizeof(State)==1492, "Update the state schema and migration");
template<class File>
bool storeCampaign(File* file,const State& state){
    SaveHeader header{};header.sum=checksum(state);
    if(!file || !acceptable(header,state))return false;
    int start=file->GetPosition();
    if(start<0)return false;
    file->Write(&header,sizeof(header));
    if(file->GetPosition()-start!=int(sizeof(header)))return false;
    file->Write(&state,sizeof(state));
    return file->GetPosition()-start==int(sizeof(header)+sizeof(state));
}

template<class File>
bool loadCampaign(File* file,State& state){
    if(!file)return false;
    SaveHeader header{};State candidate{};
    if(file->Read(&header,sizeof(header))!=int(sizeof(header)))return false;
    if(header.signature!=SaveHeader{}.signature || header.bytes!=sizeof(State) || header.version!=DataVersion)return false;
    if(file->Read(&candidate,sizeof(candidate))!=int(sizeof(candidate)))return false;
    if(!acceptable(header,candidate))return false;
    state=candidate;
    return true;
}
}
