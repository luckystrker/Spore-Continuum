#pragma once
namespace offline {
inline void missionCards(Inspector& layouts){
    using continuity::InputBus;
    const int fold=history::Fold;
    EXPECT(!mission::Status{}.valid() && !mission::overview(-1,fold,false).valid());
    EXPECT(!mission::overview(4,0,false).valid());
    for(bool en:{false,true}){
        for(int charge:{0,100}){
            layouts.compact(mission::overview(0,fold,en,charge));
            layouts.compact(mission::overview(0,fold,en,charge,3400));
        }
        layouts.compact(mission::overview(1,fold,en));
        layouts.compact(mission::overview(2,fold,en,20));
        layouts.compact(mission::village(fold,en,9999,60,20));
        layouts.compact(mission::village(fold,en,0,0,0));
        layouts.compact(mission::overview(3,fold,en,16,99999999));
        for(int hull:{-1,0,100})layouts.compact(mission::overview(4,fold,en,hull));
        for(bool missile:{false,true})for(int shield:{-1,0,100})for(int hp:{-1,0,100})for(int energy:{0,15,180}){
            mission::Flight f;
            f.target=hp;f.energy=energy;f.shield=shield;f.rocket=missile;
            layouts.compact(f.card(fold,en));
            f.armed=true;layouts.compact(f.card(fold,en));
            f.inRange=true;layouts.compact(f.card(fold,en));
            f.aligned=true;layouts.compact(f.card(fold,en));
            f.cooldown=2450;layouts.compact(f.card(fold,en));
        }
    }
    InputBus keys;
    EXPECT(!keys.press(VK_F6,true) && !keys.press(VK_F5,true));
    keys.canOpen=keys.visible=true;keys.mode=Stage::Space;
    for(int key=VK_F7;key<=VK_F9;++key){
        keys.pilot=true;
        EXPECT(!keys.press(key,true) && !keys.queue);
        keys.ship(true);
        EXPECT(!keys.press(key,true,2) && !keys.queue);
        EXPECT(keys.press(key,true) && keys.queue==InputBus::SpaceLock+key-VK_F7);
        keys.queue=0;EXPECT(keys.press(key,true) && !keys.queue);
        EXPECT(keys.press(key,false) && keys.press(key,true) && keys.queue);
        keys.ship(false);EXPECT(!keys.queue && !keys.held[key] && !keys.press(key,true));
    }
    keys.clear();keys.mode=Stage::Cell;
    EXPECT(keys.press(VK_F7,true) && keys.queue==plankton::Burst);
    keys.clear();keys.mode=Stage::Tribe;
    EXPECT(!keys.press('W',true) && !keys.press(VK_F7,true));
    keys.mode=Stage::City;keys.pilot=true;
    EXPECT(keys.press('W',true) && keys.press('W',false));
    EXPECT(keys.movement().y>0 && keys.movement().y==0);
    keys.clear();keys.mode=Stage::Creature;keys.visible=false;
    EXPECT(!keys.press(VK_F6,true) && !keys.press(VK_F7,true));
    EXPECT(!keys.press(-1,true) && !keys.press(256,true));
    EXPECT(keys.press(VK_F5,true) && continuity::requested);
    continuity::requested=false;
    EXPECT(keys.press(VK_F5,true) && !continuity::requested);
    EXPECT(keys.press(VK_F5,false));
}
}
