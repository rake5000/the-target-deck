/* THE TARGET DECK intel rules. Author: Rake5000.
 * Layouts checked against the shipped 114-B and 115 x64 PDB research.
 * All campaign state uses the engine's existing serialized fields.
 */
#include <stddef.h>
#include <limits.h>
#pragma pack(push, 4)
/* DK2 114-B / 115: shared campaign layouts and guarded native accesses. */
typedef struct {
    uint32_t seed, hash, scenarios; int density;
    uint32_t enemy_group, location;
    unsigned char has_legacy_filter, padding[7];
    uint64_t legacy_filter;
} TdRmg;
typedef struct {
    int capacity; uint32_t padding;
    uint32_t *items; int count;
    unsigned char user_memory, tail[3];
} TdEnemyGroups;
typedef struct {
    int x, y, day, validity; char file[128];
    unsigned char optional, padding[3]; int parent, reward, amount, intel;
    uint32_t rmg_padding;
    TdRmg rmg;
} TdMap;
typedef struct { unsigned char bytes[0x260]; } TdResult;
typedef struct {
    char file[128]; int type; uint32_t squad, seed, counter, flags;
    int difficulty, duration, day, intel, count;
    TdMap *maps; TdResult *results;
    void *events; int event_count, last_played; uint64_t time;
} TdProgress;
typedef struct {
    char file[128]; uint32_t hash; int location;
    unsigned char procedural, padding[7]; TdRmg rmg; TdEnemyGroups enemy_groups;
    int first, last, weight; unsigned char duplicates, padding2[3];
    int day; unsigned char optional, padding3[3]; int parent; uint32_t tail_padding;
} TdMission;
typedef struct { int x,y,width,height; uint32_t name,description; } TdLocation;

typedef struct {
    char unit[32]; void *locations; int location_count, padding;
    TdMission *missions; int mission_count, maximum;
} TdStructure;
#pragma pack(pop)
_Static_assert(sizeof(TdRmg) == 0x28 && offsetof(TdRmg, enemy_group) == 0x10 &&
    offsetof(TdRmg, location) == 0x14 && offsetof(TdRmg, has_legacy_filter) == 0x18 &&
    offsetof(TdRmg, legacy_filter) == 0x20, "random map settings layout");
_Static_assert(sizeof(TdEnemyGroups) == 0x18 && offsetof(TdEnemyGroups, items) == 8 &&
    offsetof(TdEnemyGroups, count) == 16 && offsetof(TdEnemyGroups, user_memory) == 20, "enemy group list layout");
_Static_assert(offsetof(TdMission, rmg) == 0x90 && offsetof(TdMission, enemy_groups) == 0xb8 &&
    offsetof(TdMission, first) == 0xd0 && offsetof(TdMission, parent) == 0xe8, "mission layout");
_Static_assert(sizeof(TdMap) == 0xd0, "progress map layout");
_Static_assert(sizeof(TdMission) == 0xf0, "mission definition layout");
_Static_assert(sizeof(TdResult) == 0x260, "result stride");
_Static_assert(sizeof(TdStructure) == 0x40, "structure layout");
_Static_assert(offsetof(TdProgress, maps) == 0xa8, "progress pointer layout");
_Static_assert(offsetof(TdMap, rmg) == 0xa8, "RMG layout");
_Static_assert(sizeof(TdProgress) == 0xd0, "campaign layout");

enum { TD_HIDDEN = 1000000, TD_RESERVES = 7 };
typedef void (*TdGenerate)(TdProgress *, TdStructure *);
typedef void (*TdNext)(TdProgress *);
typedef void (*TdRewards)(TdMap *, void *);
typedef void (*TdFilename)(const char *, uint32_t, uint32_t, int, char *);
static TdGenerate td_generate_original;
static TdNext td_next_original;
static TdRewards td_rewards_original;
static TdFilename td_filename;
typedef uint32_t (*TdPickGroup)(const uint32_t *, int, uint32_t);
static TdPickGroup td_pick_group;
static void td_bind_enemy_group(TdRmg *rmg, const TdEnemyGroups *groups) {
    /* Match vanilla new-map selection: use the chosen template list and
     * final seed, not the pre-rebinding template's RMG settings. Legacy
     * filter state is retained on untouched saved maps only. */
    rmg->enemy_group=td_pick_group(groups->items,groups->count,rmg->seed);
    rmg->has_legacy_filter=0;
    rmg->legacy_filter=0;
    memset(rmg->padding,0,sizeof(rmg->padding));
}

static bool td_ours(const TdProgress *p) {
    return p && p->type == 0 && memchr(p->file, 0, 128) &&
        !strcmp(p->file, "data/campaigns/tod_small_blocks_combined.xml");
}
static bool td_special(const TdMap *m) {
    /* Callers scope this to THE TARGET DECK; cost identifies locked targets. */
    return m->intel > 0;
}
static uint32_t td_hash(const char *s) {
    uint32_t h = 2166136261u;
    if (!*s) return 0;
    while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h;
}
/* Results are a packed list, not parallel to maps. Offset 0x200 is
 * StaticString<512>::m_hash (not the separate mapFileHash at 0x204). */
static bool td_played(const TdProgress *p, const TdMap *m) {
    uint32_t hash = td_hash(m->file);
    if (!p->results || !hash) return false;
    for (int i = 0; i < p->count; ++i) {
        uint32_t stored; memcpy(&stored, p->results[i].bytes + 0x200, 4);
        if (!stored) break;
        if (stored == hash && !strncmp((const char *)p->results[i].bytes, m->file, 128)) return true;
    }
    return false;
}
/* Vanilla ToD uses optional=false. Its optional=true flag invokes the
 * Operation side-mission warning, despite our targets having independent
 * ToD lifetimes. Normalize existing unplayed targets without touching dates,
 * reward data, results, seeds, intel balances or other campaigns. */
static int td_normalize_targets(TdProgress *p) {
    if (!td_ours(p)) return 0;
    int changed=0;
    for (int i=0;i<p->count;++i) {
        TdMap *m=p->maps+i;
        if (td_special(m) && m->optional && !td_played(p,m)) {m->optional=0;++changed;}
    }
    return changed;
}
static uint32_t td_seed(TdProgress *p) {
    uint32_t x = p->seed - p->counter++ * 0x4ad685b3u;
    x = (x >> 8) ^ x; x += 0x68e31da4u;
    x ^= x << 8; x *= 0x1b56c4e9u; x ^= x >> 8;
    return x ? x : 1;
}
#include "td_pool.h"
static const TdPoolEntry *td_meta_file(const char *file) {
    for (size_t i=0;i<TD_POOL_COUNT;++i) if (!strcmp(file,td_pool[i].file)) return td_pool+i;
    return NULL;
}
static const TdPoolEntry *td_meta_hash(uint32_t hash) {
    for (size_t i=0;i<TD_POOL_COUNT;++i) if (hash==td_pool[i].hash) return td_pool+i;
    return NULL;
}
static bool td_used(uint32_t family,const uint32_t *used,int count) {
    for (int i=0;i<count;++i) if (used[i]==family) return true;
    return false;
}
/* Prefer unused families, then relax uniqueness if an objective has too few
 * compatible choices. Day/night/source variants retain their family weights. */
static TdMission *td_choose(TdProgress *p,TdStructure *source,int bucket,
        bool capture,bool apartment,bool locked,uint32_t last,
        const uint32_t *used,int used_count) {
    for (int pass=0;pass<3;++pass) {
        uint32_t total=0;
        for (int i=0;i<source->mission_count;++i) {
            TdMission *m=source->missions+i;const TdPoolEntry *e=td_meta_file(m->file);
            if (!e || !m->procedural || e->area>1024 || (bucket>=0 && e->bucket!=bucket) ||
                (capture && !(m->rmg.scenarios&9u)) || (apartment && !e->apartment) ||
                (locked && (e->area<640 || !(m->rmg.scenarios&3u))) ||
                (pass<2 && e->family==last) || (pass==0 && td_used(e->family,used,used_count))) continue;
            uint32_t weight=m->weight>0 ? (uint32_t)m->weight : 1;
            if (locked) weight*=1+(e->area-640)/128;
            total+=weight;
        }
        if (!total) continue;
        uint32_t roll=td_seed(p)%total;
        for (int i=0;i<source->mission_count;++i) {
            TdMission *m=source->missions+i;const TdPoolEntry *e=td_meta_file(m->file);
            if (!e || !m->procedural || e->area>1024 || (bucket>=0 && e->bucket!=bucket) ||
                (capture && !(m->rmg.scenarios&9u)) || (apartment && !e->apartment) ||
                (locked && (e->area<640 || !(m->rmg.scenarios&3u))) ||
                (pass<2 && e->family==last) || (pass==0 && td_used(e->family,used,used_count))) continue;
            uint32_t weight=m->weight>0 ? (uint32_t)m->weight : 1;
            if (locked) weight*=1+(e->area-640)/128;
            if (roll<weight) return m;
            roll-=weight;
        }
    }
    return NULL;
}
/* Largest-remainder apportionment rounds the 60/30/10 mix to whole missions. */
static void td_quotas(TdProgress *p,int count,int out[3]) {
    const int weights[3]={6,3,1};int remainders[3],assigned=0;
    for (int b=0;b<3;++b) {out[b]=count*weights[b]/10;remainders[b]=count*weights[b]%10;assigned+=out[b];}
    while (assigned<count) {
        int start=td_seed(p)%3,best=start;
        for (int j=1;j<3;++j) {int b=(start+j)%3;if (remainders[b]>remainders[best]) best=b;}
        ++out[best];remainders[best]=-1;++assigned;
    }
}
static void td_bind(TdProgress *p,TdMap *map,const TdMission *source,bool capture,bool locked) {
    const TdPoolEntry *e=td_meta_file(source->file);uint32_t location=map->rmg.location;
    map->rmg=source->rmg;map->rmg.seed=td_seed(p);map->rmg.hash=e->hash;
    map->rmg.location=location;
    td_bind_enemy_group(&map->rmg,&source->enemy_groups);
    map->rmg.density=locked ? 10 : source->rmg.density+p->difficulty;
    if (capture) map->rmg.scenarios=8;
    if (locked) map->rmg.scenarios=2;
}
/* Spread every new pin over distinct safe sectors, including parked targets.
 * Existing relevant pins reserve their sectors; old expired pins do not.
 */
static void td_place(TdProgress *p, int start) {
    bool occupied[34] = {false};
    for (int i = 0; i < start; ++i) {
        TdMap *m = p->maps + i;
        if (m->day != TD_HIDDEN && m->day + m->validity < p->day) continue;
        if (!td_special(m) && (m->day - 1) / 7 != (p->duration - 1) / 7) continue;
        for (int s = 0; s < 34; ++s)
            if (m->x == -300 + (s % 6) * 190 && m->y == -318 + (s / 6) * 155) occupied[s] = true;
    }
    for (int i = start; i < p->count; ++i) {
        int s;
        /* Deterministic shuffle offset, retaining all 34 distinct choices. */
        for (s = 0; s < 34; ++s) {
            int slot = (s * 13 + p->seed % 34) % 34;
            if (occupied[slot]) continue;
            occupied[slot] = true;
            p->maps[i].x = -300 + (slot % 6) * 190;
            p->maps[i].y = -318 + (slot / 6) * 155;
            break;
        }
    }
}
/* Reveal one reserve after the next day begins. Native results charge intel
 * once per first attempt; a failed target is retired too, with no win reward.
 * This avoids leaving an unplayable failed target blocking the chain.
 */
static void td_advance(TdProgress *p, int previous_day) {
    if (!td_ours(p)) return;
    td_normalize_targets(p);
    bool active = false, completed_today = false;
    int pending = -1;
    for (int i = 0; i < p->count; ++i) {
        TdMap *m = p->maps + i;
        if (!td_special(m)) continue;
        if (m->day == TD_HIDDEN) { if (pending < 0) pending = i; continue; }
        if (!td_played(p, m)) { active = true; continue; }
        if (m->day + m->validity > previous_day) m->validity = previous_day - m->day;
        if (m->day + m->validity >= p->day) completed_today = true;
    }
    if (!active && !completed_today && pending >= 0) {
        p->maps[pending].day = p->day;
        p->maps[pending].validity = p->duration + 1 - p->day;
    }
}

/* The engine still owns selection, allocation, MapStats construction and map
 * generation. We reserve seven extra slots in its allocation (21 -> 28).
 * Only this tour appends entries, up to seven unplayed special targets total.
 */
/* ProcGenScratch experiment: exactly one of each objective per new day.
 * Runs after native scheduling, before the engine builds its generation queue.
 * Existing maps, seeds, locations and all Target Deck policies are preserved.
 * Author: Rake5000. */
static bool td_apartment(const TdProgress *p) {
    return p && p->type == 0 && memchr(p->file,0,128) &&
        !strcmp(p->file,"data/campaigns/tod_medium_apartment_rmg_v1.xml");
}
static void td_apartment_objectives(TdProgress *p,int start) {
    static const uint32_t objectives[3]={4u,8u,2u}; /* HOSTAGE, ABDUCTION, CLEAR_MAP */
    for (int i=start;i<p->count;++i) {
        int slot=0;
        for (int j=start;j<i;++j) if (p->maps[j].day==p->maps[i].day) ++slot;
        p->maps[i].rmg.scenarios=objectives[slot%3];
    }
}
typedef struct {
    TdProgress *p; TdStructure *source,config; TdLocation scheduling_area;
    int *saved_dates,saved_count;
    TdMission filtered[512]; int mode,start,first_day,filtered_count;
} TdGenerationContext;
/* The scheduler borrows the config for the call. Give each filtered
 * record its own backing allocation, marked user memory for the native
 * list; free it ourselves, never through the game allocator. */
static bool td_clone_mission(TdMission *out,const TdMission *in) {
    const TdEnemyGroups *g=&in->enemy_groups;
    if(g->count<0 || g->capacity<g->count || (g->count && !g->items)) return false;
    memcpy(out,in,offsetof(TdMission,enemy_groups));
    memcpy(&out->first,&in->first,sizeof(*out)-offsetof(TdMission,first));
    memset(&out->enemy_groups,0,sizeof(out->enemy_groups));
    if(g->count) {
        size_t bytes=(size_t)g->count*sizeof(uint32_t);
        out->enemy_groups.items=malloc(bytes);
        if(!out->enemy_groups.items) return false;
        memcpy(out->enemy_groups.items,g->items,bytes);
        out->enemy_groups.capacity=out->enemy_groups.count=g->count;
        out->enemy_groups.user_memory=1;
    }
    return true;
}
static void td_release_filtered(TdGenerationContext *ctx) {
    for(int i=0;i<ctx->filtered_count;++i) free(ctx->filtered[i].enemy_groups.items);
    ctx->filtered_count=0;
}
static TdStructure *td_generation_begin_for_days(TdProgress *p,TdStructure *source,TdGenerationContext *ctx,bool absolute_days) {
    ctx->p=p;ctx->source=source;ctx->start=p->count;ctx->first_day=p->duration+1;ctx->mode=0;ctx->saved_dates=NULL;ctx->saved_count=0;ctx->filtered_count=0;
    if (td_apartment(p) && source->maximum==303) {ctx->mode=2;return source;}
    if (!td_ours(p) || source->maximum!=203 || source->mission_count<1 || source->mission_count>128) return source;
    td_normalize_targets(p);
    int count=0,captures=0;
    /* 115 continuation reports filtering against the campaign day (day 8
     * on week two). Keep the weekly policy, but translate the temporary
     * native candidate windows to that week's campaign dates. 114-B uses
     * week-relative dates. Never rewrite the source or saved mission dates. */
    const int day_offset=absolute_days ? p->duration : 0;
    /* On days 1 and 4 select capture-capable templates. Only one mission on
     * each of these days is then forced to capture; all others keep source
     * objective choices. Keep the engine's 512-candidate bound. */
    for (int i = 0; i < source->mission_count; ++i) {
        TdMission *m = source->missions + i;
        const int ranges[4][2] = {{1,1},{2,3},{4,4},{5,7}};
        bool capture = m->procedural && (m->rmg.scenarios & (1u | 8u));
        if (capture) ++captures;
        for (int r = 0; r < 4; ++r) {
            if ((r == 0 || r == 2) && !capture) continue;
            int first = m->first > ranges[r][0] ? m->first : ranges[r][0];
            int last = m->last < ranges[r][1] ? m->last : ranges[r][1];
            if (first > last) continue;
            if (!td_clone_mission(ctx->filtered+count,m)) {td_release_filtered(ctx);return source;}
            ++ctx->filtered_count;
            ctx->filtered[count].first = first+day_offset; ctx->filtered[count].last = last+day_offset;
            ++count;
        }
    }
    if(captures<3 || !count) {td_release_filtered(ctx);return source;}
    ctx->config=*source;ctx->config.missions=ctx->filtered;ctx->config.mission_count=count;ctx->mode=1;
    /* Native continuation seeds its placement graph from surviving pins.
     * Tiny per-template rectangles can exhaust eligible positions before day
     * seven. Selection may use the whole safe canvas; td_place owns the final
     * 34 icon positions. No source template/objective weights are changed. */
    ctx->scheduling_area=(TdLocation){-380,-380,1110,900,td_hash("target_deck_schedule"),0};
    if(source->locations && source->location_count>0)
        ctx->scheduling_area.description=((TdLocation *)source->locations)[0].description;
    ctx->config.locations=&ctx->scheduling_area;ctx->config.location_count=1;
    for(int i=0;i<count;++i)ctx->filtered[i].location=0;
    /* The native placement graph starts from still-available old pins. Our
     * parked targets have a future sentinel and keep that graph alive across
     * weeks, so its finite remaining positions eventually run out. Hide old
     * dates only during scheduling; results/filenames and allocation count
     * stay intact. Restore before queue construction or policy inspection. */
    if(ctx->start>0) {
        ctx->saved_dates=malloc((size_t)ctx->start*2*sizeof(int));
        if(!ctx->saved_dates){ctx->mode=0;td_release_filtered(ctx);return source;}
        ctx->saved_count=ctx->start;
        for(int i=0;i<ctx->start;++i){ctx->saved_dates[i*2]=p->maps[i].day;ctx->saved_dates[i*2+1]=p->maps[i].validity;p->maps[i].day=-TD_HIDDEN;p->maps[i].validity=0;}
    }
    return &ctx->config;
}
static TdStructure *td_generation_begin(TdProgress *p,TdStructure *source,TdGenerationContext *ctx) {
    return td_generation_begin_for_days(p,source,ctx,false);
}
static void td_generation_end(TdGenerationContext *ctx) {
    TdProgress *p=ctx->p;TdStructure *source=ctx->source;
    int start=ctx->start,first_day=ctx->first_day;
    for(int i=0;i<ctx->saved_count;++i){p->maps[i].day=ctx->saved_dates[i*2];p->maps[i].validity=ctx->saved_dates[i*2+1];}
    free(ctx->saved_dates);ctx->saved_dates=NULL;ctx->saved_count=0;
    td_release_filtered(ctx);
    if(ctx->mode==2) {td_apartment_objectives(p,start);return;}
    if(ctx->mode!=1) return;
    /* Allocation is old_count+28: at most 21 ordinary maps plus seven
     * reserves. Enforce the actual schedule, not only the requested roll.
     * This runs before the engine queues/generated map files are created. */
    for(int day=first_day;day<first_day+7;++day) {
        int present=0;
        for(int i=start;i<p->count;++i)if(p->maps[i].day==day)++present;
        while(present<2 && p->count-start<21) {
            TdMap *m=p->maps+p->count;memset(m,0,sizeof(*m));
            m->day=day;m->validity=1+(int)(td_seed(p)%3);m->parent=-1;
            m->rmg.location=ctx->scheduling_area.description;
            ++p->count;td_filename(p->file,p->squad,p->seed,p->count,m->file);++present;
        }
    }
    int normal_end = p->count;
    int normal_count=normal_end-start,quota[3],buckets[21],apartment_index=-1;
    td_quotas(p,normal_count,quota);
    for (int i=0;i<normal_count;++i) if (p->maps[start+i].day==first_day+1) {apartment_index=i;break;}
    int remaining[3]={quota[0],quota[1],quota[2]};
    if (apartment_index>=0) --remaining[0];
    for (int i=0;i<normal_count;++i) {
        if (i==apartment_index) {buckets[i]=0;continue;}
        int total=remaining[0]+remaining[1]+remaining[2],roll=td_seed(p)%total,b=0;
        while (roll>=remaining[b]) {roll-=remaining[b];++b;}
        buckets[i]=b;--remaining[b];
    }
    bool forced[2]={false};uint32_t used[21]={0},last_family=0;int used_count=0;
    for (int i=start;i<normal_end;++i) {
        TdMap *m=p->maps+i;
        int slot=m->day==first_day ? 0 : m->day==first_day+3 ? 1 : -1;
        bool capture=slot>=0 && !forced[slot];
        TdMission *choice=td_choose(p,source,buckets[i-start],capture,i-start==apartment_index,false,last_family,used,used_count);
        if (choice) {
            td_bind(p,m,choice,capture,false);
            last_family=td_meta_file(choice->file)->family;used[used_count++]=last_family;
        }
        if (m->reward==2 && m->intel==2 && m->validity>=14) m->validity-=14;
        m->reward=m->amount=m->intel=0;
        if (capture) {m->rmg.scenarios=8;m->reward=4;m->amount=1;forced[slot]=true;}
    }
    int reserves=0;uint32_t last_locked=0;
    for (int i=0;i<start;++i) {
        TdMap *m=p->maps+i;
        if (!td_special(m)) continue;
        const TdPoolEntry *e=td_meta_hash(m->rmg.hash);
        if (!td_played(p,m)) {
            ++reserves;
            /* Old oversized/small reserves are replaced only when extending
             * the tour, before the native generation queue is constructed. */
            if (!e || e->area<640 || e->area>1024) {
                TdMission *choice=td_choose(p,source,-1,false,false,true,last_locked,NULL,0);
                if (choice) {td_bind(p,m,choice,false,true);e=td_meta_file(choice->file);}
            }
        }
        if (e) last_locked=e->family;
    }
    while (reserves<TD_RESERVES && normal_count>0) {
        TdMission *choice=td_choose(p,source,-1,false,false,true,last_locked,NULL,0);
        if (!choice) break;
        TdMap *m=p->maps+p->count;*m=p->maps[start];
        td_bind(p,m,choice,false,true);last_locked=td_meta_file(choice->file)->family;
        m->day=TD_HIDDEN;m->validity=0;
        m->optional=0;m->parent=-1;m->reward=2;m->amount=(p->flags&1u)?2:1;m->intel=2;
        ++p->count;td_filename(p->file,p->squad,p->seed,p->count,m->file);++reserves;
    }
    td_place(p, start);
    /* Before NextDay the new campaign is at day zero. Show target on day 1. */
    bool active = false;
    for (int i = 0; i < p->count; ++i)
        if (td_special(p->maps + i) && p->maps[i].day != TD_HIDDEN && !td_played(p, p->maps + i)) {
            /* The engine queues only current/future maps on continuation.
             * Re-date the same unplayed file/seed so it can be regenerated. */
            p->maps[i].day = first_day;
            p->maps[i].validity = p->duration + 1 - p->maps[i].day;
            active = true;
        }
    if (!active) for (int i = 0; i < p->count; ++i) {
        TdMap *m = p->maps + i;
        if (td_special(m) && m->day == TD_HIDDEN) { m->day = first_day; m->validity = p->duration + 1 - first_day; break; }
    }
}
static void td_generate(TdProgress *p,TdStructure *source) {
    TdGenerationContext ctx={0};
    TdStructure *config=td_generation_begin(p,source,&ctx);
    td_generate_original(p,config);
    td_generation_end(&ctx);
}
static void td_next(TdProgress *p) {
    int day = p->day;
    td_next_original(p);
    td_advance(p, day);
}
static void td_rewards_prepare(TdMap *m, void *generated) {
    int scenario; memcpy(&scenario, (unsigned char *)generated + 0x58, 4);
    if (memchr(m->file, 0, 128) && strstr(m->file, "data/maps_campaign/tod_small_blocks_combined_") == m->file && scenario == 4 && !td_special(m)) {
        m->reward = 4; m->amount = 1;
    }

}

static void td_rewards(TdMap *m,void *generated) {td_rewards_prepare(m,generated);td_rewards_original(m,generated);}

/* Inspect every generated objective before drawing the tour. The engine's
 * OnFinishedGeneratingToD reward pass skips maps whose reward is zero, so a
 * hook in AddRewardsToMap alone cannot discover random capture missions.
 * This also repairs unplayed missions in already generated campaign saves.
 */
typedef void *(*TdResolve)(const char *);
typedef bool (*TdRender)(void *, void *, TdProgress *);
static TdResolve td_resolve, td_load_campaign_map;
static TdRender td_render_original;
static int td_repair_intel(TdProgress *p) {
    if (!td_ours(p)) return 0;
    td_normalize_targets(p);
    int repaired = 0;
    for (int i=0; i<p->count; ++i) {
        TdMap *m=p->maps+i;
        if (!memchr(m->file,0,128) || !m->file[0] || td_played(p,m)) continue;
        if (td_special(m)) {
            if (m->reward!=2) continue;
            /* Campaign flag bit 0 is Ironman. The engine doubles stars/XP,
             * then adds explicit mission honors without a multiplier. */
            int amount=(p->flags & 1u) ? 2 : 1;
            if (m->amount==amount) continue;
            void *map=td_resolve(m->file);
            if (!map) continue;
            m->amount=amount;
            td_rewards_original(m,map);
            ++repaired;
            continue;
        }
        if (m->reward==4 && m->amount==1) continue;
        void *map=td_resolve(m->file);
        /* The reward pass skips zero-reward maps, so capture candidates may
         * still be on disk when the progress page prepares its buttons. */
        if (!map && td_load_campaign_map && m->rmg.seed && (m->rmg.scenarios & 9u) &&
            m->day != TD_HIDDEN && (int64_t)m->day + m->validity >= p->day &&
            !strncmp(m->file, "data/maps_campaign/tod_small_blocks_combined_",
                     sizeof("data/maps_campaign/tod_small_blocks_combined_") - 1)) {
            map=td_load_campaign_map(m->file);
        }
        if (!map) continue;
        int scenario; memcpy(&scenario,(unsigned char *)map+0x58,4);
        if (scenario!=4) continue;
        m->reward=4; m->amount=1;
        td_rewards_original(m,map);
        ++repaired;
    }
    return repaired;
}
typedef void (*TdOversizeReport)(const char *,int,int);
static TdOversizeReport td_oversize_report;
typedef struct { int indices[64],days[64],hidden; } TdRenderContext;
static void td_render_begin(TdProgress *p,TdRenderContext *ctx) {
    td_repair_intel(p);
    /* Validate final terrain too. Fail closed for new-pool maps if a source
     * pack ever generates outside its declared canvas. Mask only for drawing;
     * never write a hidden day into a save. Legacy excluded templates keep
     * their old layouts until a new stretch/tour is generated. */
    int *indices=ctx->indices,*days=ctx->days,hidden=0;
    if (td_ours(p)) for (int i=0;i<p->count && hidden<64;++i) {
        TdMap *m=p->maps+i;
        if (m->day==TD_HIDDEN || m->day+m->validity<p->day || td_played(p,m) || !td_meta_hash(m->rmg.hash)) continue;
        void *map=td_resolve(m->file);if (!map) continue;
        int width,height;memcpy(&width,(unsigned char *)map+0x20,4);memcpy(&height,(unsigned char *)map+0x24,4);
        if (width>0 && height>0 && (uint64_t)width*(uint64_t)height>1024u) {
            indices[hidden]=i;days[hidden++]=m->day;m->day=TD_HIDDEN;
            if (td_oversize_report) td_oversize_report(m->file,width,height);
        }
    }
    ctx->hidden=hidden;
}
static void td_render_end(TdProgress *p,TdRenderContext *ctx) {
    for(int i=0;i<ctx->hidden;++i) p->maps[ctx->indices[i]].day=ctx->days[i];
}
static bool td_render(void *page,void *gui,TdProgress *p) {
    TdRenderContext ctx={0};td_render_begin(p,&ctx);
    bool result=td_render_original(page,gui,p);td_render_end(p,&ctx);return result;
}
