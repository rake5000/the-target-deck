/* Behavioral harness for the actual shipped policy functions. Rake5000. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#ifdef TD_NATIVE_ADAPTER
#include "target_deck_native.c"
#else
#include "td_intel.h"
#endif
#define CHECK(x) do { if (!(x)) { error_line=__LINE__; goto done; } } while (0)
static uint32_t random_state;
static int error_line, generated_calls, reward_calls, selected_capture[2];
static bool mock_absolute_days;
static uint32_t rng(void) { random_state=random_state*1664525u+1013904223u; return random_state; }
static uint32_t pick_group(const uint32_t *items,int count,uint32_t seed) {
    return count>0 ? items[seed%(uint32_t)count] : 0x12345678u;
}
static void filename(const char *campaign, uint32_t squad, uint32_t seed, int index, char *out) {
    (void)campaign;
    snprintf(out,128,"data/maps_campaign/tod_small_blocks_combined_%u_%u_%d.xml",squad,seed,index);
}
static void next(TdProgress *p) { if (p->day<p->duration) ++p->day; }
static void rewards(TdMap *m, void *g) {
    ++reward_calls; memcpy((char *)g+0x6c,&m->reward,4); memcpy((char *)g+0x70,&m->amount,4);
}
/* Model the verified engine contract: packed arrays, old+28 capacity,
 * 2-3 selections/day and source settings plus squad danger modifier. */
static void generate(TdProgress *p,TdStructure *s) {
    ++generated_calls;
    int capacity=p->count+28;
    TdMap *maps=calloc(capacity,sizeof(TdMap));
    TdResult *results=calloc(capacity,sizeof(TdResult));
    if (p->count) { memcpy(maps,p->maps,p->count*sizeof(TdMap)); memcpy(results,p->results,p->count*sizeof(TdResult)); }
    free(p->maps); free(p->results); p->maps=maps; p->results=results;
    int start=p->duration;
    p->duration+=7;
    for(int day=1;day<=7;++day) {
        int candidates[512],count=0;
        int filter_day=mock_absolute_days ? start+day : day;
        for(int i=0;i<s->mission_count;++i)
            if(s->missions[i].first<=filter_day && s->missions[i].last>=filter_day) candidates[count++]=i;
        if(!count) { error_line=__LINE__; return; }
        int n=s->maximum==303 ? 3 : 2+rng()%2;
        for(int j=0;j<n;++j) {
            TdMission *m=s->missions+candidates[rng()%count];
            TdMap *map=p->maps+p->count++;
            map->day=start+day; map->validity=1+rng()%3;
            map->rmg=m->rmg; map->rmg.density+=p->difficulty;
            map->rmg.seed=rng(); td_bind_enemy_group(&map->rmg,&m->enemy_groups); filename(p->file,p->squad,p->seed,p->count,map->file);
            if(day==1||day==4) selected_capture[day==4]=!!(map->rmg.scenarios&9);
            if(rng()%7==0) { map->reward=2;map->amount=1;map->intel=2;map->validity+=14; }
        }
    }
}
static void play(TdProgress *p,TdMap *m,int stars) {
    int i=0;
    while(i<p->count) {
        uint32_t h;memcpy(&h,p->results[i].bytes+0x200,4);
        if(!h) break;
        ++i;
    }
    strcpy((char *)p->results[i].bytes,m->file);
    uint32_t hash=td_hash(m->file);
    memcpy(p->results[i].bytes+0x200,&hash,4);
    memcpy(p->results[i].bytes+0x20c,&stars,4);
    p->intel-=m->intel;
}
static int active(TdProgress *p) {
    int found=-1;
    for(int i=0;i<p->count;++i) if(td_special(p->maps+i) && p->maps[i].day<=p->day && !td_played(p,p->maps+i)) {
        if(found>=0) return -2;
        found=i;
    }
    return found;
}
/* Rebuild the campaign object and both arrays, as a save/load would. No
 * policy globals may be required to resume the intel chain. */
static void reload(TdProgress *p) {
    TdProgress copy=*p;
    copy.maps=malloc((p->count+28)*sizeof(TdMap));
    copy.results=malloc((p->count+28)*sizeof(TdResult));
    memcpy(copy.maps,p->maps,p->count*sizeof(TdMap));
    memcpy(copy.results,p->results,p->count*sizeof(TdResult));
    free(p->maps);free(p->results); *p=copy;
}
typedef struct { uint32_t template_index, scenario_flags; int weight, density; } TdFixtureMission;
__declspec(dllexport) int run_intel_tests(uint32_t seed,int mode,
        const TdFixtureMission *entries,int count,uint32_t *seen_new_scenarios) {
    TdProgress p={0};TdMission missions[128]={0};TdStructure s={0};
    error_line=generated_calls=reward_calls=0; random_state=seed;
    td_generate_original=generate;td_next_original=next;td_rewards_original=rewards;td_filename=filename;td_pick_group=pick_group;
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");p.seed=seed;p.squad=99;p.difficulty=seed%5;p.flags=seed&1u;
    CHECK(count > 0 && count <= 128);
    for(int i=0;i<count;++i) {
        const TdFixtureMission *entry=entries+i;
        CHECK(entry->template_index<TD_POOL_COUNT);
        const TdPoolEntry *meta=td_pool+entry->template_index;
        TdMission *m=missions+i;strcpy(m->file,meta->file);m->procedural=1;m->first=1;m->last=7;
        m->weight=entry->weight;m->duplicates=1;
        m->rmg.scenarios=entry->scenario_flags;m->rmg.density=entry->density;
        m->rmg.hash=meta->hash;m->rmg.enemy_group=0xdeadbeefu;
    }
    s.missions=missions;s.mission_count=count;s.maximum=203;
    if(mode==2) strcpy(p.file,"data/campaigns/tod_shrine_district.xml");
    char persistent_file[128]={0};uint32_t persistent_seed=0;
    for(int week=0;week<8;++week) {
        int start=p.count; selected_capture[0]=selected_capture[1]=0;
        td_generate(&p,&s);
        CHECK(!error_line);CHECK(generated_calls==week+1);CHECK(p.duration==(week+1)*7);
        if(mode==2) {CHECK(p.count-start>=14 && p.count-start<=21);p.day=p.duration;continue;}
        CHECK(selected_capture[0] && selected_capture[1]);
        int capture_days[7]={0},ordinary[7]={0},unplayed=0,sizes[3]={0},apartment=0;uint32_t last_locked=0;
        for(int i=start;i<p.count;++i) {
            TdMap *m=p.maps+i;
            const TdPoolEntry *e=td_meta_hash(m->rmg.hash);CHECK(e && e->area<=1024);
            if(td_special(m)) { CHECK(e->area>=640);CHECK(e->family!=last_locked);last_locked=e->family; CHECK(m->rmg.scenarios==2);CHECK(m->rmg.density==10);CHECK(m->intel==2);CHECK(m->amount==((p.flags&1u)?2:1)); }
            else {
                ++sizes[e->bucket];if(e->apartment) ++apartment;
                int d=m->day-week*7-1;CHECK(d>=0 && d<7);++ordinary[d];
                if(m->rmg.scenarios==8) { ++capture_days[d];CHECK(m->reward==4 && m->amount==1); }
                if(m->rmg.scenarios==16 || m->rmg.scenarios==32 || m->rmg.scenarios==64) {
                    *seen_new_scenarios |= m->rmg.scenarios;
                    CHECK(!m->reward && !m->amount);
                }
                CHECK(!m->intel);CHECK(m->validity>=1 && m->validity<=3);
            }
            CHECK(m->x>=-300 && m->x<=650 && m->y>=-318 && m->y<=457);
            for(int j=start;j<i;++j) CHECK(m->x!=p.maps[j].x || m->y!=p.maps[j].y);
            for(int j=0;j<i;++j) CHECK(strcmp(m->file,p.maps[j].file));
        }
        CHECK(capture_days[0]==1 && capture_days[3]==1);CHECK(apartment>=1);
        int n=sizes[0]+sizes[1]+sizes[2];const int target[3]={6,3,1};
        for(int b=0;b<3;++b) {int delta=sizes[b]*10-n*target[b];CHECK(delta>-10 && delta<10);}

        for(int d=0;d<7;++d) CHECK(ordinary[d]>=2 && ordinary[d]<=3);
        for(int i=0;i<p.count;++i) if(td_special(p.maps+i) && !td_played(&p,p.maps+i)) ++unplayed;
        CHECK(unplayed==7);
        td_next(&p);
        if(mode==0) {
            int a=active(&p);CHECK(a>=0);
            if(!week) {strcpy(persistent_file,p.maps[a].file);persistent_seed=p.maps[a].rmg.seed;}
            CHECK(!strcmp(persistent_file,p.maps[a].file));CHECK(persistent_seed==p.maps[a].rmg.seed);
            CHECK(p.maps[a].day==week*7+1);
        }
        for(int d=1;d<=7;++d) {
            CHECK(p.day==week*7+d);
            int a=active(&p);CHECK(a>=0);CHECK(p.maps[a].day+p.maps[a].validity>p.day);
            /* Refusing the optional mission must leave it unchanged. */
            if(mode==0) {
                TdMap before=p.maps[a]; reload(&p);td_advance(&p,p.day);
                CHECK(!memcmp(&before,p.maps+a,sizeof(before)));
            } else if(d%2==1 || week%2==1) {
                p.intel+=2;play(&p,p.maps+a,(d==5)?0:3);
                td_advance(&p,p.day);CHECK(active(&p)==-1);
                reload(&p);td_advance(&p,p.day);CHECK(active(&p)==-1);
            }
            if(d<7) td_next(&p);
        }
    }
    if(mode!=2) {
        TdMap m={0};unsigned char generated[0x130]={0};int value=4;
        filename(p.file,1,1,1,m.file);memcpy(generated+0x58,&value,4);
        td_rewards(&m,generated);CHECK(m.reward==4 && m.amount==1);CHECK(reward_calls==1);
        m.reward=0;m.amount=0;value=1;memcpy(generated+0x58,&value,4);
        td_rewards(&m,generated);CHECK(!m.reward && !m.amount);
        strcpy(m.file,"data/maps_campaign/another_tour_1.xml");value=4;memcpy(generated+0x58,&value,4);
        td_rewards(&m,generated);CHECK(!m.reward && !m.amount);
    }
done:
    free(p.maps);free(p.results);return error_line;
}

static unsigned char repair_maps[4][0x130];
static void *resolve_repair(const char *file) {
    for(int i=0;i<4;++i) {
        char expected[128];filename("",99,123,i+1,expected);
        if(!strcmp(file,expected)) return repair_maps[i];
    }
    return NULL;
}
static bool render_repaired(void *page,void *gui,TdProgress *p) {
    (void)page;(void)gui;
    return p->maps[0].reward==4 && p->maps[0].amount==1;
}
__declspec(dllexport) int run_repair_tests(void) {
    TdProgress p={0}; TdMap maps[4]={0},before[4];TdResult results[4]={0};
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");
    p.maps=maps;p.results=results;p.count=4;p.day=6;p.duration=7;p.intel=0;
    error_line=reward_calls=0;memset(repair_maps,0,sizeof(repair_maps));
    td_resolve=resolve_repair;td_rewards_original=rewards;td_render_original=render_repaired;
    for(int i=0;i<4;++i) {
        filename("",99,123,i+1,maps[i].file);maps[i].day=5;maps[i].validity=2;
        int scenario=i==1?1:4;memcpy(repair_maps[i]+0x58,&scenario,4);
    }
    maps[2].reward=4;maps[2].amount=1;
    play(&p,maps+3,3);
    memcpy(before,maps,sizeof(maps));
    /* This random abduction starts at reward zero, matching Burning Devil.
     * Model the engine guard that prevented the old hook from running. */
    for(int i=0;i<4;++i) if(maps[i].reward) td_rewards(maps+i,repair_maps[i]);
    CHECK(maps[0].reward==0);
    reward_calls=0;
    CHECK(td_render(NULL,NULL,&p));CHECK(reward_calls==1);
    CHECK(maps[0].reward==4 && maps[0].amount==1);
    CHECK(!memcmp(before+1,maps+1,sizeof(TdMap)*3));
    TdMap repaired=maps[0];repaired.reward=0;repaired.amount=0;
    CHECK(!memcmp(&repaired,before,sizeof(TdMap)));
    CHECK(p.day==6 && p.duration==7 && p.intel==0);
    CHECK(td_repair_intel(&p)==0 && reward_calls==1);
    maps[0].reward=maps[0].amount=0;
    strcpy(p.file,"data/campaigns/tod_shrine_district.xml");
    CHECK(td_repair_intel(&p)==0 && maps[0].reward==0);
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");
    int scenario=2;memcpy(repair_maps[0]+0x58,&scenario,4);
    CHECK(td_repair_intel(&p)==0 && maps[0].reward==0);
 done:
    return error_line;
}

static int unopened_loads;
static void *resolve_unopened(const char *file) {
    (void)file;
    return NULL;
}
static void *load_unopened(const char *file) {
    ++unopened_loads;
    return resolve_repair(file);
}
__declspec(dllexport) int run_unopened_capture_test(void) {
    TdProgress p={0};TdMap maps[4]={0};TdResult results[4]={0};
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");
    p.maps=maps;p.results=results;p.count=4;p.day=2;p.duration=7;
    error_line=reward_calls=unopened_loads=0;
    memset(repair_maps,0,sizeof(repair_maps));
    td_resolve=resolve_unopened;td_load_campaign_map=load_unopened;td_rewards_original=rewards;
    for(int i=0;i<4;++i) {
        filename("",99,123,i+1,maps[i].file);
        maps[i].day=2; maps[i].validity=1;
        maps[i].rmg.seed=696831493; maps[i].rmg.scenarios=10;
        int scenario=i==1 ? 1 : 4;
        memcpy(repair_maps[i]+0x58,&scenario,4);
    }
    maps[2].day=1;maps[2].validity=0;
    play(&p,maps+3,3);
    CHECK(td_repair_intel(&p)==1);
    CHECK(unopened_loads==2 && reward_calls==1);
    CHECK(maps[0].reward==4 && maps[0].amount==1);
    CHECK(!maps[1].reward && !maps[2].reward && !maps[3].reward && !p.intel);
    CHECK(td_repair_intel(&p)==0 && reward_calls==1);
 done:
    td_load_campaign_map=NULL;
    return error_line;
}

__declspec(dllexport) int run_ironman_tests(void) {
    TdProgress p={0};TdMap maps[4]={0},before[4];TdResult results[4]={0};
    error_line=reward_calls=0;memset(repair_maps,0,sizeof(repair_maps));
    td_resolve=resolve_repair;td_rewards_original=rewards;
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");
    p.maps=maps;p.results=results;p.count=4;p.day=6;p.duration=7;p.intel=2;p.flags=1;
    for(int i=0;i<4;++i) {
        filename("",99,123,i+1,maps[i].file);maps[i].day=5;maps[i].validity=3;
        maps[i].reward=2;maps[i].amount=1;maps[i].intel=2;maps[i].optional=1;maps[i].rmg.density=10;
        int scenario=1;memcpy(repair_maps[i]+0x58,&scenario,4);
    }
    maps[1].day=TD_HIDDEN;maps[1].validity=0;
    maps[3].reward=4;maps[3].amount=1;maps[3].intel=0;maps[3].optional=0;
    int capture=4;memcpy(repair_maps[3]+0x58,&capture,4);
    play(&p,maps+2,3);p.intel=2;
    memcpy(before,maps,sizeof(maps));before[0].optional=0;before[1].optional=0;
    CHECK(td_repair_intel(&p)==2 && reward_calls==2);
    CHECK(maps[0].amount==2 && maps[1].amount==2);
    CHECK(td_special(maps) && td_special(maps+1));
    CHECK(!memcmp(maps+2,before+2,sizeof(TdMap)*2));
    for(int i=0;i<2;++i) {TdMap m=maps[i];m.amount=1;CHECK(!memcmp(&m,before+i,sizeof(m)));int a;memcpy(&a,repair_maps[i]+0x70,4);CHECK(a==2);}
    CHECK(p.day==6 && p.duration==7 && p.intel==2);
    CHECK(td_repair_intel(&p)==0 && reward_calls==2);
    td_advance(&p,6);CHECK(active(&p)==0);CHECK(maps[1].day==TD_HIDDEN);
    p.flags=0x10; /* Other flags alone must never trigger Ironman rewards. */
    CHECK(td_repair_intel(&p)==2 && maps[0].amount==1 && maps[1].amount==1);
    p.flags=0x11;CHECK(td_repair_intel(&p)==2 && maps[0].amount==2 && maps[1].amount==2);
    maps[0].amount=1;strcpy(p.file,"data/campaigns/tod_shrine_district.xml");
    CHECK(td_repair_intel(&p)==0 && maps[0].amount==1);
 done:
    return error_line;
}

__declspec(dllexport) int run_size_migration_tests(void) {
    TdProgress p={0};TdMission missions[TD_POOL_COUNT]={0};TdStructure config={0};TdMap completed;
    error_line=0;random_state=47;td_generate_original=generate;td_filename=filename;td_pick_group=pick_group;
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");p.count=4;p.day=7;p.duration=7;p.flags=1;p.seed=42;
    p.maps=calloc(4,sizeof(TdMap));p.results=calloc(4,sizeof(TdResult));
    for(int i=0;i<4;++i) {
        TdMap *m=p.maps+i;filename(p.file,99,42,i+1,m->file);
        m->day=i==0||i==3?1:TD_HIDDEN;m->validity=i==0?7:0;
        m->optional=1;m->reward=2;m->amount=2;m->intel=2;m->rmg.density=10;m->rmg.hash=0xdeadbeef;m->rmg.seed=777;
    }
    for(size_t i=0;i<TD_POOL_COUNT;++i) {
        strcpy(missions[i].file,td_pool[i].file);missions[i].procedural=1;missions[i].first=1;missions[i].last=7;
        missions[i].weight=td_pool[i].weight;missions[i].rmg.scenarios=td_pool[i].flags;
        if(td_pool[i].area<640) p.maps[1].rmg.hash=td_pool[i].hash;
    }
    play(&p,p.maps+3,3);completed=p.maps[3];
    config.missions=missions;config.mission_count=TD_POOL_COUNT;config.maximum=203;
    td_generate(&p,&config);CHECK(!error_line);CHECK(p.duration==14);
    for(int i=0;i<3;++i) {
        const TdPoolEntry *e=td_meta_hash(p.maps[i].rmg.hash);CHECK(e && e->area>=640 && e->area<=1024);
        CHECK(p.maps[i].rmg.seed!=777);CHECK(td_special(p.maps+i));CHECK(p.maps[i].amount==2);
        char expected[128];filename(p.file,99,42,i+1,expected);CHECK(!strcmp(p.maps[i].file,expected));
    }
    CHECK(p.maps[0].day==8 && p.maps[1].day==TD_HIDDEN && p.maps[2].day==TD_HIDDEN);
    CHECK(!memcmp(&completed,p.maps+3,sizeof(completed)));
 done:
    free(p.maps);free(p.results);return error_line;
}
static int guard_expected_day,guard_reports;
static bool guard_render(void *page,void *gui,TdProgress *p) {
    (void)page;(void)gui;return p->maps[0].day==guard_expected_day;
}
static void guard_report(const char *file,int width,int height) {(void)file;(void)width;(void)height;++guard_reports;}
__declspec(dllexport) int run_footprint_tests(void) {
    TdProgress p={0};TdMap map={0};TdResult result={0};error_line=guard_reports=0;
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");p.count=1;p.day=6;p.duration=7;p.maps=&map;p.results=&result;
    filename(p.file,99,123,1,map.file);map.day=6;map.validity=3;map.reward=4;map.amount=1;map.rmg.hash=td_pool[0].hash;
    td_resolve=resolve_repair;td_render_original=guard_render;td_oversize_report=guard_report;
    int width=32,height=32;memcpy(repair_maps[0]+0x20,&width,4);memcpy(repair_maps[0]+0x24,&height,4);
    guard_expected_day=6;CHECK(td_render(NULL,NULL,&p));CHECK(!guard_reports);
    width=128;height=8;memcpy(repair_maps[0]+0x20,&width,4);memcpy(repair_maps[0]+0x24,&height,4);
    CHECK(td_render(NULL,NULL,&p));CHECK(!guard_reports);
    width=33;height=32;memcpy(repair_maps[0]+0x20,&width,4);memcpy(repair_maps[0]+0x24,&height,4);
    guard_expected_day=TD_HIDDEN;CHECK(td_render(NULL,NULL,&p));CHECK(guard_reports==1 && map.day==6 && map.validity==3);
    strcpy(p.file,"data/campaigns/tod_shrine_district.xml");guard_expected_day=6;
    CHECK(td_render(NULL,NULL,&p));CHECK(guard_reports==1 && map.day==6);
 done:
    td_oversize_report=NULL;return error_line;
}

__declspec(dllexport) int run_apartment_tests(void) {
    TdProgress p={0};TdStructure config={0};TdMission mission={0};
    error_line=0;random_state=123;
    strcpy(p.file,"data/campaigns/tod_medium_apartment_rmg_v1.xml");
    p.type=0;p.seed=123;config.maximum=303;config.missions=&mission;config.mission_count=1;
    strcpy(mission.file,"data/maps_random/ProcGenScratch.xml");
    mission.first=1;mission.last=7;mission.procedural=1;mission.rmg.scenarios=14;
    td_generate_original=generate;
    td_generate(&p,&config);CHECK(p.count==21 && p.duration==7);
    TdMap before[21];memcpy(before,p.maps,sizeof(before));
    td_generate(&p,&config);CHECK(p.count==42 && p.duration==14);
    CHECK(!memcmp(before,p.maps,sizeof(before)));
    for (int day=1;day<=14;++day) {
        int count=0;uint32_t mask=0;
        for(int i=0;i<p.count;++i) if(p.maps[i].day==day) {
            uint32_t objective=p.maps[i].rmg.scenarios;
            CHECK(objective==2 || objective==4 || objective==8);
            CHECK(!(mask&objective));mask|=objective;++count;
        }
        CHECK(count==3 && mask==14);
    }
    free(p.maps);free(p.results);p.maps=NULL;p.results=NULL;p.count=p.duration=0;
    strcpy(p.file,"data/campaigns/tod_shrine_district.xml");
    td_generate(&p,&config);
    for(int i=0;i<p.count;++i) CHECK(p.maps[i].rmg.scenarios==14);
done:
    free(p.maps);free(p.results);return error_line;
}

__declspec(dllexport) int run_optional_flag_tests(void) {
    TdProgress p={0};TdMap maps[3]={0},before[3];TdResult results[3]={0};error_line=0;
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");p.maps=maps;p.results=results;p.count=3;p.day=11;p.duration=14;p.intel=3;
    for(int i=0;i<3;++i) {filename(p.file,99,123,i+1,maps[i].file);maps[i].day=11;maps[i].validity=4;maps[i].optional=1;}
    maps[0].intel=2;maps[0].reward=2;maps[0].amount=1;maps[0].rmg.density=10;
    maps[1].intel=1;maps[1].reward=3;maps[1].amount=9;maps[1].rmg.density=4;
    memcpy(before,maps,sizeof(maps));
    CHECK(td_normalize_targets(&p)==2);CHECK(td_special(maps) && td_special(maps+1) && !td_special(maps+2));
    before[0].optional=before[1].optional=0;CHECK(!memcmp(before,maps,sizeof(maps)));
    CHECK(p.day==11 && p.duration==14 && p.intel==3);CHECK(td_normalize_targets(&p)==0);
    maps[0].optional=1;strcpy(p.file,"data/campaigns/tod_shrine_district.xml");
    CHECK(td_normalize_targets(&p)==0 && maps[0].optional==1);
 done:
    return error_line;
}

#ifdef TD_NATIVE_ADAPTER
/* The engine's day-8 filtering error escaped the relative-day-only mock.
 * Exercise the real pre/post adapter with each profile's day convention.
 * Confirm native selection succeeds before the post-hook repairs shortfalls. */
__declspec(dllexport) int run_native_rollover_tests(void) {
    TdProgress p={0};TdMission missions[TD_POOL_COUNT]={0};TdStructure source={0};DK2ML_Regs r={0};
    bool previous_build=build115,previous_mock=mock_absolute_days;
    error_line=0;random_state=321;td_filename=filename;td_pick_group=pick_group;
    for(size_t i=0;i<TD_POOL_COUNT;++i) {
        TdMission *m=missions+i;
        strcpy(m->file,td_pool[i].file);m->procedural=1;m->first=1;m->last=7;
        m->weight=td_pool[i].weight;m->duplicates=1;
        m->rmg.scenarios=td_pool[i].flags;m->rmg.density=5;m->rmg.hash=td_pool[i].hash;
    }
    source.missions=missions;source.mission_count=TD_POOL_COUNT;source.maximum=203;
    for(int profile=0;profile<2;++profile) {
        build115=mock_absolute_days=profile!=0;
        strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");p.seed=321;p.squad=99;
        for(int week=0;week<3;++week) {
            int old_count=p.count,first=week*7+1,offset=profile ? week*7 : 0;
            r.rcx=(uintptr_t)&p;r.rdx=(uintptr_t)&source;
            CHECK(generation_pre(&r,NULL)==DK2ML_CALL_ORIGINAL && r.scratch[0]);
            TdGenerationContext *ctx=(void *)(uintptr_t)r.scratch[0];
            bool windows=ctx->mode==1 && ctx->config.mission_count>0;
            for(int i=0;i<ctx->config.mission_count;++i) {
                TdMission *m=ctx->config.missions+i;
                if(m->first<1+offset || m->last>7+offset || m->first>m->last) windows=false;
            }
            selected_capture[0]=selected_capture[1]=0;
            generate(&p,(void *)(uintptr_t)r.rdx);
            bool native_ok=!error_line && p.count-old_count>=14 && p.count-old_count<=21 &&
                selected_capture[0] && selected_capture[1];
            generation_post(&r,NULL);
            CHECK(windows && native_ok);
            CHECK(p.duration==week*7+7 && p.count-old_count<=28);
            for(size_t i=0;i<TD_POOL_COUNT;++i) CHECK(missions[i].first==1 && missions[i].last==7);
            for(int day=first;day<first+7;++day) {
                int count=0;
                for(int i=old_count;i<p.count;++i)
                    if(!td_special(p.maps+i) && p.maps[i].day==day) ++count;
                CHECK(count>=2 && count<=3);
            }
            p.day=p.duration;
        }
        free(p.maps);free(p.results);memset(&p,0,sizeof(p));
    }
done:
    build115=previous_build;mock_absolute_days=previous_mock;
    free(p.maps);free(p.results);return error_line;
}

__declspec(dllexport) int run_native_adapter_tests(void) {
    TdProgress p={0};TdMission missions[TD_POOL_COUNT]={0};TdStructure source={0};DK2ML_Regs r={0};
    error_line=0;random_state=91;td_filename=filename;td_pick_group=pick_group;td_rewards_original=rewards;
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");p.seed=123;p.squad=99;
    for(size_t i=0;i<TD_POOL_COUNT;++i) {
        strcpy(missions[i].file,td_pool[i].file);missions[i].procedural=1;missions[i].first=1;missions[i].last=7;
        missions[i].weight=td_pool[i].weight;missions[i].rmg.scenarios=td_pool[i].flags;
    }
    source.missions=missions;source.mission_count=TD_POOL_COUNT;source.maximum=203;
    r.rcx=(uintptr_t)&p;r.rdx=(uintptr_t)&source;r.rdi=0x222;
    CHECK(generation_pre(&r,NULL)==DK2ML_CALL_ORIGINAL);CHECK(r.scratch[0]);
    TdGenerationContext *ctx=(void *)(uintptr_t)r.scratch[0];CHECK(ctx->mode==1 && r.rdx==(uintptr_t)&ctx->config);
    CHECK(ctx->config.missions==ctx->filtered && ctx->config.mission_count>0);
    generate(&p,(void *)(uintptr_t)r.rdx);r.rax=0x123456;r.rdx=0x4321;
    generation_post(&r,NULL);CHECK(r.rax==0x123456 && r.rdx==0x4321 && r.rdi==0x222);
    CHECK(p.duration==7 && p.count>=21 && p.count<=28);
    for(int i=0;i<p.count;++i) {const TdPoolEntry *e=td_meta_hash(p.maps[i].rmg.hash);CHECK(e && e->area<=1024);}
    free(p.maps);free(p.results);memset(&p,0,sizeof(p));
    strcpy(p.file,"data/campaigns/tod_medium_apartment_rmg_v1.xml");source.maximum=303;
    r.rcx=(uintptr_t)&p;r.rdx=(uintptr_t)&source;
    CHECK(generation_pre(&r,NULL)==DK2ML_CALL_ORIGINAL);CHECK(r.scratch[0]);
    generate(&p,(void *)(uintptr_t)r.rdx);generation_post(&r,NULL);CHECK(p.count==21);
    for(int i=0;i<21;++i) {const uint32_t flags[3]={4,8,2};CHECK(p.maps[i].rmg.scenarios==flags[i%3]);}
    free(p.maps);free(p.results);memset(&p,0,sizeof(p));
    strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");p.maps=calloc(1,sizeof(TdMap));p.results=calloc(1,sizeof(TdResult));p.count=1;p.day=6;p.duration=7;
    filename(p.file,99,123,1,p.maps[0].file);p.maps[0].day=6;p.maps[0].validity=3;p.maps[0].reward=4;p.maps[0].amount=1;p.maps[0].rmg.hash=td_pool[0].hash;
    memset(repair_maps,0,sizeof(repair_maps));int width=33,height=32;
    memcpy(repair_maps[0]+0x20,&width,4);memcpy(repair_maps[0]+0x24,&height,4);td_resolve=resolve_repair;td_oversize_report=guard_report;
    r.r8=(uintptr_t)&p;CHECK(render_pre(&r,NULL)==DK2ML_CALL_ORIGINAL);CHECK(p.maps[0].day==TD_HIDDEN);
    r.rax=1;render_post(&r,NULL);CHECK(p.maps[0].day==6 && r.rax==1);
    r.rcx=(uintptr_t)&p;CHECK(day_pre(&r,NULL)==DK2ML_CALL_ORIGINAL);next(&p);r.rax=99;day_post(&r,NULL);CHECK(p.day==7 && r.rax==99);
    strcpy(p.file,"data/campaigns/tod_shrine_district.xml");r.rdx=(uintptr_t)&source;r.r8=(uintptr_t)&p;
    CHECK(generation_pre(&r,NULL)==DK2ML_CALL_ORIGINAL && !r.scratch[0]);CHECK(render_pre(&r,NULL)==DK2ML_CALL_ORIGINAL && !r.scratch[0]);
 done:
    free(p.maps);free(p.results);return error_line;
}
#endif

/* Real placement can return a partial or empty week. Verify the postcondition
 * independently of the daily-roll test/model. */
__declspec(dllexport) int run_schedule_shortfall_tests(void) {
 error_line=0;
 for(int partial=0;partial<3;++partial) {
  TdProgress p={0};TdMission missions[TD_POOL_COUNT]={0};TdStructure s={0};TdGenerationContext ctx={0};
  strcpy(p.file,"data/campaigns/tod_small_blocks_combined.xml");p.seed=19350;p.counter=198789;p.squad=2630615822;p.day=7;p.duration=7;
  p.maps=calloc(28,sizeof(TdMap));p.results=calloc(28,sizeof(TdResult));td_filename=filename;td_pick_group=pick_group;
  for(size_t i=0;i<TD_POOL_COUNT;++i){TdMission *m=missions+i;strcpy(m->file,td_pool[i].file);m->procedural=1;m->first=1;m->last=7;m->weight=td_pool[i].weight;m->duplicates=1;m->rmg.scenarios=td_pool[i].flags;m->rmg.density=5;m->rmg.hash=td_pool[i].hash;}
  s.missions=missions;s.mission_count=TD_POOL_COUNT;s.maximum=203;
  td_generation_begin(&p,&s,&ctx);p.duration=14;
  int existing=partial==0?0:partial==1?6:7;
  for(int i=0;i<existing;++i){TdMap *m=p.maps+p.count++;m->day=8+(partial==1?i/2:i);m->validity=1;filename(p.file,p.squad,p.seed,p.count,m->file);}
  td_generation_end(&ctx);
  CHECK(p.count<=28);
  for(int day=8;day<=14;++day){int count=0;for(int i=0;i<p.count;++i)if(!td_special(p.maps+i)&&p.maps[i].day==day){++count;CHECK(td_meta_hash(p.maps[i].rmg.hash));CHECK(p.maps[i].file[0]);}CHECK(count>=2&&count<=3);}
  for(int day=8;day<=11;day+=3){int captures=0;for(int i=0;i<p.count;++i)if(p.maps[i].day==day&&!td_special(p.maps+i)&&p.maps[i].rmg.scenarios==8&&p.maps[i].reward==4)++captures;CHECK(captures>=1);}
  free(p.maps);free(p.results);continue;
 done:free(p.maps);free(p.results);return error_line;
 }
 return 0;
}

/* ABI, deep-copy isolation and final seed/group coupling. */
__declspec(dllexport) int run_114_layout_tests(void) {
    TdMission original={0},copy={0};TdProgress p={0};TdMap map={0};
    uint32_t ids[]={11,22,33};error_line=0;
    original.enemy_groups=(TdEnemyGroups){3,0,ids,3,0,{0}};
    original.rmg=(TdRmg){.enemy_group=999,.has_legacy_filter=1,.legacy_filter=0xff};
    original.first=1;original.last=7;
    strcpy(original.file,td_pool[0].file);
    td_pick_group=pick_group;
    CHECK(td_clone_mission(&copy,&original));
    CHECK(copy.enemy_groups.items!=ids && copy.enemy_groups.count==3 && copy.enemy_groups.user_memory);
    CHECK(!memcmp(copy.enemy_groups.items,ids,sizeof(ids)));
    copy.enemy_groups.items[0]=44;CHECK(ids[0]==11);
    p.seed=98;map.rmg.location=123;
    td_bind(&p,&map,&original,false,false);
    CHECK(map.rmg.enemy_group==ids[map.rmg.seed%3] && map.rmg.location==123);
    CHECK(!map.rmg.has_legacy_filter && !map.rmg.legacy_filter);
    original.enemy_groups.count=0;td_bind(&p,&map,&original,false,true);
    CHECK(map.rmg.enemy_group==0x12345678u);
#ifdef TD_NATIVE_ADAPTER
    unsigned char *client=calloc(1,0xfe2e0);
    if(!client){error_line=__LINE__;goto done;}
    void *maps[]={&map,&original};void **items=maps;int count=2;
    memcpy(client+0xfe2d0,&items,sizeof(items));memcpy(client+0xfe2d8,&count,4);
    bool bounds=map_at(client,-1)==NULL && map_at(client,0)==&map && map_at(client,1)==&original && map_at(client,2)==NULL;
    free(client);CHECK(bounds);
#endif
done:
    free(copy.enemy_groups.items);return error_line;
}
