#pragma once
#include "History.h"
#include <new>
#include <memory>
namespace history {
// Separate versioned sections let one chapter change without reinterpreting
// the previous one's bytes. A pending record is never exposed during reading.
struct Heading { Id tag=0,version=0,bytes=0,digest=0; };
template<class T>Id stamp(const T& part){
    static_assert(std::is_trivially_copyable<T>::value,"Only campaign values are serializable");
    auto* p=reinterpret_cast<const unsigned char*>(&part);
    Id sum=2166136261u;
    for(size_t i=0;i<sizeof(T);++i)sum=(sum^p[i])*16777619u;
    return sum;
}
template<class File>struct Output {
    File* file;
    bool send(const void* ptr,unsigned n){
        if(!file || !ptr)return false;
        int start=file->GetPosition();if(start<0)return false;
        file->Write(ptr,n);
        return file->GetPosition()-start==int(n);
    }
    template<class Current,class Old,class Convert>
    bool upgrade(Id tag,Id rev,const Current& part,Convert){return section(tag,rev,part);}
    template<class T>bool section(Id tag,Id rev,const T& part){
        Heading h{tag,rev,sizeof(T),stamp(part)};
        return send(&h,sizeof(h)) && send(&part,sizeof(part));
    }
};
template<class File>struct Input {
    File* file;
    template<class T>bool read(T& part){return file && file->Read(&part,sizeof(T))==int(sizeof(T));}
    template<class T>bool section(Id tag,Id revision,T& part){
        Heading h{};
        return read(h) && h.tag==tag && h.version==revision && h.bytes==sizeof(T) &&
               read(part) && stamp(part)==h.digest;
    }
    template<class New,class Old,class Convert>
    bool upgrade(Id tag,Id revision,New& part,Convert migrate){
        Heading h{};
        if(!read(h) || h.tag!=tag)return false;
        if(h.version==revision)return h.bytes==sizeof(New) && read(part) && stamp(part)==h.digest;
        if(h.version+1!=revision || h.bytes!=sizeof(Old))return false;
        std::unique_ptr<Old> prior(new(std::nothrow) Old{});
        return prior && read(*prior) && h.digest==stamp(*prior) && migrate(*prior,part);
    }
};
struct SavedV1 {
    Id game=None;
    Stage mode=Stage::None;
    uint32_t elapsedSeconds=0;
};
inline bool convert(const SavedV1& source,Book& now){
    if(source.game==None)return source.mode==Stage::None && !source.elapsedSeconds;
    if(!stage(source.mode))return false;
    now.second=source.elapsedSeconds;now.turn=now.second/5;
    return now.enter(source.game,source.mode,{}) && now.valid();
}
template<class Full,class File>bool write(File* file,Full& state){
    Output<File> writer{file};
    return file && state.valid() && state.transfer(writer);
}
template<class Full,class File>bool read(File* file,Full& state){
    if(!file)return false;
    std::unique_ptr<Full> next(new(std::nothrow) Full{});
    Input<File> reader{file};
    if(!next || !next->transfer(reader) || !next->valid())return false;
    static_assert(std::is_trivially_copyable<Full>::value,"Snapshots cannot contain owners");
    memcpy(&state,next.get(),sizeof(Full));return true;
}
}
