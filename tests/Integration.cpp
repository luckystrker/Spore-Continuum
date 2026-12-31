// The only executable built from this entry point is the offline test.
// It never loads an engine DLL, creates windows or registers strategies.
#ifndef CONTINUUM_OFFLINE
#error This program is an offline test only
#endif
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include "../src/tribe/Tribe.cpp"
#include "Inspect.h"
#include "Worlds.h"
#include "Biosphere.h"
#include "Flight.h"
#include "Cards.h"
#include "Economy.h"
#include "Politics.h"
int main(){
    SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
    setvbuf(stdout,nullptr,_IONBF,0);
    puts("Offline test. Engine imports are forbidden.");
    checks::Inspector layouts("game-panels.tsv");
    offline::persistence();
    offline::missionCards(layouts);
    puts("Tribe");offline::tribePanels(layouts);
    puts("Civilization");offline::cityPanels(layouts);
    puts("Space");offline::spacePanels(layouts);
    offline::economy::run();
    offline::politics::run();
    offline::lab::run();
    offline::helm::run(layouts);
    EXPECT(!GetModuleHandleW(L"SporeModAPI.dll"));
    return layouts.result();
}
