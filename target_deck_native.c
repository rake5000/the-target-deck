/* THE TARGET DECK native module. Author: Rake5000. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "third_party/dk2ml/dk2ml.h"
#include "target_deck_patches.h"
#include "td_intel.h"
DK2ML_PLUGIN_MANIFEST(3,"THE TARGET DECK","6.2.1-dev","Rake5000","",114);
static const DK2ML_API *td_api;
static unsigned char *td_image,*minimum_target,*minimum_thunk;
static unsigned char minimum_patch[sizeof(expected)];
static bool minimum_applied,capacity_applied;
/* 114-B allocates both maps and result records using old_count+21 in RSI.
 * Three-byte EAX adjustment, not the four-byte 114-A R15D instruction. */
static const unsigned char capacity_original[]={0x83,0xc0,0x15};
static const unsigned char capacity_patch[]={0x83,0xc0,0x1c};
static const unsigned char capacity_input_guard[]={0x8b,0x81,0xa4,0,0,0,0x4c,0x8b,0xe2};
static const unsigned char capacity_consumer_guard[]={0x48,0x63,0xf0,0x4c,0x8b,0xe9};
static const unsigned char stride_guard[]={0xb8,0xd0,0,0,0,0x48,0xf7,0xe6};
static const unsigned char result_stride_guard[]={0xb8,0x60,0x02,0,0,0x48,0xf7,0xe6};
static const unsigned char maximum_guard[]={0x45,0x8b,0x44,0x24,0x3c};
static const unsigned char count_store_guard[]={0x44,0x89,0x64,0x24,0x54};
static const unsigned char continuation_guard[]={0x45,0x85,0xe4,0x0f,0x84,0xb4,0x06,0,0,0x4c,0x8b,0x85,0xe8,0x20,0,0};
static const unsigned char mission_stride_guard[]={0x48,0x05,0xf0,0,0,0};
static bool guard_bytes(const char *name,uintptr_t rva,const unsigned char *want,size_t n) {
    const unsigned char *actual=td_image+rva;
    for(size_t i=0;i<n;++i) if(actual[i]!=want[i]) {
        td_api->Log("114-B guard failed: %s RVA 0x%llx expected %02x actual %02x",
                    name,(unsigned long long)(rva+i),(unsigned)want[i],(unsigned)actual[i]);
        return false;
    }
    return true;
}
#define TD_GUARD(name,rva,bytes) guard_bytes(name,rva,bytes,sizeof(bytes))
static bool scheduler_guards(void) {
    return TD_GUARD("allocation input",0x1809b,capacity_input_guard) &&
           TD_GUARD("capacity",0x180a4,capacity_original) &&
           TD_GUARD("capacity consumer",0x180af,capacity_consumer_guard) &&
           TD_GUARD("map allocation stride",0x180bd,stride_guard) &&
           TD_GUARD("result allocation stride",0x18196,result_stride_guard) &&
           TD_GUARD("configured maximum",0x1848e,maximum_guard) &&
           TD_GUARD("initial count local",0x184f0,count_store_guard) &&
           TD_GUARD("minimum block",0x184f5,expected) &&
           TD_GUARD("minimum continuation",0x18509,continuation_guard) &&
           TD_GUARD("mission stride",0x1853f,mission_stride_guard);
}
static bool write_code(void *at,const void *data,SIZE_T count) {
    DWORD old,ignored;if(!VirtualProtect(at,count,PAGE_EXECUTE_READWRITE,&old)) return false;
    memcpy(at,data,count);VirtualProtect(at,count,old,&ignored);FlushInstructionCache(GetCurrentProcess(),at,count);return true;
}
static void restore_patches(void) {
    if(minimum_applied && !memcmp(minimum_target,minimum_patch,sizeof(expected))) write_code(minimum_target,expected,sizeof(expected));
    if(capacity_applied && !memcmp(td_image+0x180a4,capacity_patch,sizeof(capacity_patch))) write_code(td_image+0x180a4,capacity_original,sizeof(capacity_original));
    minimum_applied=capacity_applied=false;
    /* Executable storage remains allocated until exit in case a call is active. */
}
static bool install_patches(void) {
    minimum_target=td_image+0x184f5;
    if(!scheduler_guards()) return false;
    minimum_thunk=VirtualAlloc(NULL,sizeof(body)+14,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!minimum_thunk) return false;
    memcpy(minimum_thunk,body,sizeof(body));jump_to(minimum_thunk+sizeof(body),minimum_target+sizeof(expected));
    DWORD old;if(!VirtualProtect(minimum_thunk,sizeof(body)+14,PAGE_EXECUTE_READ,&old)) return false;
    FlushInstructionCache(GetCurrentProcess(),minimum_thunk,sizeof(body)+14);
    memset(minimum_patch,0x90,sizeof(expected));jump_to(minimum_patch,minimum_thunk);
    if(!write_code(td_image+0x180a4,capacity_patch,sizeof(capacity_patch))) return false;
    capacity_applied=true;
    if(!write_code(minimum_target,minimum_patch,sizeof(expected))) {restore_patches();return false;}
    minimum_applied=true;return true;
}
static int generation_pre(DK2ML_Regs *r,void *user) {
    (void)user;TdProgress *p=(TdProgress *)(uintptr_t)r->rcx;
    r->scratch[0]=0;
    if(!td_ours(p) && !td_apartment(p)) return DK2ML_CALL_ORIGINAL;
    TdGenerationContext *ctx=calloc(1,sizeof(*ctx));
    if(!ctx) {td_api->Log("Generation context allocation failed; policy skipped.");return DK2ML_CALL_ORIGINAL;}
    TdStructure *config=td_generation_begin(p,(TdStructure *)(uintptr_t)r->rdx,ctx);
    r->scratch[0]=(uintptr_t)ctx;r->rdx=(uintptr_t)config;
    return DK2ML_CALL_ORIGINAL;
}
static void generation_post(DK2ML_Regs *r,void *user) {
    (void)user;TdGenerationContext *ctx=(void *)(uintptr_t)r->scratch[0];
    if(!ctx) return;
    td_generation_end(ctx);
    if(r->rdx==(uintptr_t)&ctx->config) r->rdx=(uintptr_t)ctx->source;
    free(ctx);
}
static int day_pre(DK2ML_Regs *r,void *user) {
    (void)user;TdProgress *p=(void *)(uintptr_t)r->rcx;
    r->scratch[0]=td_ours(p) ? (uintptr_t)p : 0;
    if(r->scratch[0]) r->scratch[1]=(uint32_t)p->day;
    return DK2ML_CALL_ORIGINAL;
}
static void day_post(DK2ML_Regs *r,void *user) {
    (void)user;if(r->scratch[0]) td_advance((void *)(uintptr_t)r->scratch[0],(int)r->scratch[1]);
}
static int rewards_pre(DK2ML_Regs *r,void *user) {
    (void)user;td_rewards_prepare((void *)(uintptr_t)r->rcx,(void *)(uintptr_t)r->rdx);return DK2ML_CALL_ORIGINAL;
}
static int render_pre(DK2ML_Regs *r,void *user) {
    (void)user;TdProgress *p=(void *)(uintptr_t)r->r8;r->scratch[0]=0;
    if(!td_ours(p)) return DK2ML_CALL_ORIGINAL;
    TdRenderContext *ctx=calloc(1,sizeof(*ctx));if(!ctx) return DK2ML_CALL_ORIGINAL;
    r->scratch[0]=(uintptr_t)ctx;r->scratch[1]=(uintptr_t)p;td_render_begin(p,ctx);return DK2ML_CALL_ORIGINAL;
}
static void render_post(DK2ML_Regs *r,void *user) {
    (void)user;TdRenderContext *ctx=(void *)(uintptr_t)r->scratch[0];
    if(ctx) {td_render_end((void *)(uintptr_t)r->scratch[1],ctx);free(ctx);}
}
static void **game_client;
static int (*find_map_index)(void *, const char *);
static int (*get_or_create_campaign_map_index)(const char *);
/* Native 1.14 filename lookup traverses this same map pointer list.
 * The former GetMapByIndex helper was removed. */
static void *map_at(void *client,int index) {
    int count; void **items; void *map;
    if(!client || index<0 ||
       !read_at((unsigned char *)client+0xfe2d8,&count,sizeof(count)) || index>=count ||
       !read_at((unsigned char *)client+0xfe2d0,&items,sizeof(items)) || !items ||
       !read_at(items+index,&map,sizeof(map))) return NULL;
    return map;
}

static void *resolve_map(const char *file) {
    void *client=*game_client;
    if(!client) return NULL;
    int index=find_map_index(client,file);
    return map_at(client,index);
}
static void *load_campaign_map(const char *file) {
    if (!*game_client) return NULL;
    int index=get_or_create_campaign_map_index(file);
    return map_at(*game_client,index);
}
static void oversize(const char *file,int width,int height) {
    static bool reported;if(reported) return;reported=true;
    td_api->Log("Excluded generated terrain %dx%d above 1024m2: %s",width,height,file);
}
static struct {
    const char *name;uintptr_t rva;int count;unsigned char bytes[16];DK2ML_PreFn pre;DK2ML_PostFn post;void *target;
} hooks[]={
 {"AddContent_ToD",0x18070,14,{0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,8,0x55,0x53,0x56,0x57},generation_pre,generation_post,NULL},
 {"CampaignProgress::NextDay",0x1e000,11,{0x48,0x8b,0xc4,0x53,0x48,0x81,0xec,0,5,0,0},day_pre,day_post,NULL},
 {"CampaignProgress::AddRewardsToMap",0x1ec20,15,{0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20},rewards_pre,NULL,NULL},
 {"GameGUI::Campaign_UpdateProgressPage",0x10e590,16,{0x48,0x85,0xd2,0x0f,0x84,0x4a,0x08,0,0,0x48,0x8b,0xc4,0x48,0x89,0x48,0x08},render_pre,render_post,NULL}
};
DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *api,const DK2ML_PluginInfo *info) {
    (void)info;td_api=api;
    int version=api->GetGameVersion();
    if(version!=114) {
        api->Log("Unsupported Door Kickers 2 version %d; this build requires 114.",version);return 1;
    }
    if(GetModuleHandleW(L"DK2TourMissionMinimum.addon64")) {
        api->Log("The legacy DK2TourMissionMinimum ReShade add-on is also loaded. Remove it before using this module.");return 1;
    }
    void *symbol=api->ResolveSymbol("AddContent_ToD");if(!symbol) {api->Log("114-B: AddContent_ToD missing.");return 1;}
    td_image=(unsigned char *)symbol-0x18070;
    IMAGE_DOS_HEADER dos;IMAGE_NT_HEADERS64 nt;
    if(!read_at(td_image,&dos,sizeof(dos)) || dos.e_magic!=IMAGE_DOS_SIGNATURE ||
       dos.e_lfanew<=0 || dos.e_lfanew>0x1000 ||
       !read_at(td_image+dos.e_lfanew,&nt,sizeof(nt)) || nt.Signature!=IMAGE_NT_SIGNATURE ||
       nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
       nt.FileHeader.TimeDateStamp!=0x6b0fe9fc || nt.OptionalHeader.SizeOfImage!=0x14a5000) {
        api->Log("Unsupported executable identity; Target Deck 6.2.1-dev requires DK2 114-B.");return 1;
    }
    /* Check every symbol and original byte before enabling any callbacks. */
    for(unsigned i=0;i<4;++i) {
        hooks[i].target=api->ResolveSymbol(hooks[i].name);
        if(hooks[i].target!=td_image+hooks[i].rva) {
            api->Log("114-B symbol address mismatch: %s expected %p actual %p",hooks[i].name,td_image+hooks[i].rva,hooks[i].target);return 1;
        }
        if(!guard_bytes(hooks[i].name,hooks[i].rva,hooks[i].bytes,hooks[i].count)) return 1;
    }
    if(!scheduler_guards()) return 1;
    td_filename=(TdFilename)api->ResolveSymbol("TOD_GetMapUniqueName");
    game_client=api->ResolveSymbol("g_pGameClient");
    find_map_index=api->ResolveSymbol("GameClient::GetMapIndexByFileName");
    get_or_create_campaign_map_index=api->ResolveSymbol("Campaign_GetOrCreateMapIndex");
    td_pick_group=(TdPickGroup)api->ResolveSymbol("RandomMap_PickEnemyGroup");
    static const unsigned char filename_guard[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20};
    static const unsigned char lookup_guard[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x7c,0x24,0x10,0x48,0x63,0x81,0xd8,0xe2,0x0f,0x00,0x45,0x33,0xdb,0x48,0x8b,0xfa,0x85,0xc0,0x7e,0x4b,0x4c,0x8b,0x91,0xd0,0xe2,0x0f,0x00};
    static const unsigned char pick_guard[]={0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08,0x57,0x48,0x83,0xec,0x40};
    static const unsigned char map_load_guard[]={0x48,0x89,0x5c,0x24,0x18,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x48,0x8b,0xd1};
    static const unsigned char picker_call_guard[]={0x8b,0x97,0xc8,0,0,0,0x48,0x8b,0x8f,0xc0,0,0,0,0x44,0x8b,0x83,0xa8,0,0,0,0xe8,0x55,0x55,0x18,0,0x89,0x83,0xb8,0,0,0};
    static const unsigned char picker_helper_guard[]={0xe8,0x97,0x1a,0,0,0x8b,0xc8,0x85,0xc0};
    static const unsigned char reward_fields_guard[]={0x8b,0x81,0x98,0,0,0,0x4c,0x8b,0xf2,0x89,0x42,0x6c,0x8b,0x81,0x9c,0,0,0,0x89,0x42,0x70};
    static const unsigned char render_progress_guard[]={0x49,0x8b,0xf0};
    static const unsigned char next_day_field_guard[]={0x44,0x8b,0x83,0x9c,0,0,0};
    const struct {const char *name;const void *ptr;uintptr_t rva;} bindings[]={
        {"TOD_GetMapUniqueName",(void *)td_filename,0x17ca0},
        {"g_pGameClient",(void *)game_client,0x1039c60},
        {"GameClient::GetMapIndexByFileName",(void *)find_map_index,0x17f700},
        {"Campaign_GetOrCreateMapIndex",(void *)get_or_create_campaign_map_index,0x10c0d0},
        {"RandomMap_PickEnemyGroup",(void *)td_pick_group,0x19deb0}
    };
    for(unsigned i=0;i<sizeof(bindings)/sizeof(bindings[0]);++i) if(bindings[i].ptr!=td_image+bindings[i].rva) {
        api->Log("114-B symbol address mismatch: %s expected %p actual %p",bindings[i].name,td_image+bindings[i].rva,bindings[i].ptr);return 1;
    }
    if(!TD_GUARD("filename generator",0x17ca0,filename_guard) ||
       !TD_GUARD("map list lookup",0x17f700,lookup_guard) ||
       !TD_GUARD("campaign map loader",0x10c0d0,map_load_guard) ||
       !TD_GUARD("enemy picker",0x19deb0,pick_guard) ||
       !TD_GUARD("enemy picker call",0x18942,picker_call_guard) ||
       !TD_GUARD("enemy picker helper",0x19df14,picker_helper_guard) ||
       !TD_GUARD("reward fields",0x1ec38,reward_fields_guard) ||
       !TD_GUARD("render progress parameter",0x10e5c3,render_progress_guard) ||
       !TD_GUARD("next day field",0x1e103,next_day_field_guard)) return 1;
    td_rewards_original=(TdRewards)hooks[2].target;
    td_resolve=resolve_map;td_load_campaign_map=load_campaign_map;td_oversize_report=oversize;
    for(unsigned i=0;i<4;++i) {
        if(api->CreateSafeHook(hooks[i].target,hooks[i].pre,hooks[i].post,NULL)!=DK2ML_OK ||
           api->EnableHook(hooks[i].target)!=DK2ML_OK) {api->Log("114-B hook installation failed: %s",hooks[i].name);goto fail;}
    }
    if(!install_patches()) goto fail;
    api->Log("Ready v6.2.1-dev for Door Kickers 2 v1.14. Exact build 114-B.");
    return 0;
fail:
    restore_patches();
    for(unsigned i=0;i<4;++i) if(hooks[i].target) api->DisableHook(hooks[i].target);
    api->Log("Initialization failed; instruction patches rolled back and callbacks disabled.");return 1;
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID reserved) {
    if(reason==DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(module);
    else if(reason==DLL_PROCESS_DETACH && !reserved) restore_patches();
    return TRUE;
}
