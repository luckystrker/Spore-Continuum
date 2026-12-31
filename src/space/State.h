#pragma once
#include "Atlas.h"
#include "Age.h"
#include "Kinship.h"
#include "BioState.h"
#include "Journey.h"
#include "Exchange.h"
namespace galaxy {
struct State final:Atlas {
    CampaignLine front{};
    Age age{};
    Ties ties{};
    Biosphere life{};
    Journey journey{};
    Navy navy{};
    Exchange exchange{};
    bool valid()const{
        if(!navy.valid() || !life.valid())return false;
        for(const auto& ship:navy.ships)for(Id id:ship.hold.samples)if(id && !life.catalog.get(id))return false;
        if(!Atlas::valid() || !front.valid() || !age.valid() || !ties.valid() || !journey.valid() || !exchange.valid())return false;
        for(const auto& firm:exchange.companies){
            auto* boss=crew.get(firm.owner);
            if(!boss || boss->company!=firm.id)return false;
        }
        for(const auto& person:crew)if(person.company!=None){
            auto* firm=exchange.companies.get(person.company);
            if(!firm || firm->owner!=person.id)return false;
        }
        for(const auto& route:exchange.routes)if(route.alive()){
            auto* firm=exchange.companies.get(route.company);
            if(!firm || firm->owner!=route.owner || !worlds.get(route.from) || !worlds.get(route.to) ||
               !crew.get(route.captain) || !navy.ships.get(route.ship))return false;
        }
        return true;
    }
    template<class Archive>bool transfer(Archive& io){
        return io.section(0x4741544c,1,static_cast<Atlas&>(*this)) &&
            io.section(0x47504c54,1,front) && io.section(0x47414745,1,age) &&
            io.section(0x474b494e,1,ties) &&
            io.section(0x4742494f,1,life) &&
            io.section(0x47415645,1,journey) &&
            io.section(0x47464c54,1,navy) && io.section(0x4745434f,1,exchange);
    }
};
}
