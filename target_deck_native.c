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
DK2ML_PLUGIN_MANIFEST(3,"THE TARGET DECK","6.1.0","Rake5000","",113);
static const DK2ML_API *td_api;
static unsigned char *td_image,*minimum_target,*minimum_thunk;
static unsigned char minimum_patch[sizeof(expected)];
static bool minimum_applied,capacity_applied;
static const unsigned char capacity_original[]={0x41,0x83,0xc7,0x15};
static const unsigned char capacity_patch[]={0x41,0x83,0xc7,0x1c};
static bool write_code(void *at,const void *data,SIZE_T count) {
    DWORD old,ignored;if(!VirtualProtect(at,count,PAGE_EXECUTE_READWRITE,&old)) return false;
    memcpy(at,data,count);VirtualProtect(at,count,old,&ignored);FlushInstructionCache(GetCurrentProcess(),at,count);return true;
}
static void restore_patches(void) {
    if(minimum_applied && !memcmp(minimum_target,minimum_patch,sizeof(expected))) write_code(minimum_target,expected,sizeof(expected));
    if(capacity_applied && !memcmp(td_image+0x194bd,capacity_patch,sizeof(capacity_patch))) write_code(td_image+0x194bd,capacity_original,sizeof(capacity_original));
    minimum_applied=capacity_applied=false;
    /* Executable storage remains allocated until exit in case a call is active. */
}
static bool install_patches(void) {
    minimum_target=td_image+0x19910;
    if(memcmp(minimum_target,expected,sizeof(expected)) || memcmp(td_image+0x194bd,capacity_original,sizeof(capacity_original))) return false;
    minimum_thunk=VirtualAlloc(NULL,sizeof(body)+14,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!minimum_thunk) return false;
    memcpy(minimum_thunk,body,sizeof(body));jump_to(minimum_thunk+sizeof(body),minimum_target+sizeof(expected));
    DWORD old;if(!VirtualProtect(minimum_thunk,sizeof(body)+14,PAGE_EXECUTE_READ,&old)) return false;
    FlushInstructionCache(GetCurrentProcess(),minimum_thunk,sizeof(body)+14);
    memset(minimum_patch,0x90,sizeof(expected));jump_to(minimum_patch,minimum_thunk);
    if(!write_code(td_image+0x194bd,capacity_patch,sizeof(capacity_patch))) return false;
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
static void *(*get_map_by_index)(void *, int);

static void *resolve_map(const char *file) {
    void *client=*game_client;
    if(!client) return NULL;
    int index=find_map_index(client,file);
    return index<0 ? NULL : get_map_by_index(client,index);
}
static void oversize(const char *file,int width,int height) {
    static bool reported;if(reported) return;reported=true;
    td_api->Log("Excluded generated terrain %dx%d above 1024m2: %s",width,height,file);
}
static struct {
    const char *name;uintptr_t rva;int count;unsigned char bytes[16];DK2ML_PreFn pre;DK2ML_PostFn post;void *target;
} hooks[]={
 {"AddContent_ToD",0x19480,14,{0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,8,0x55,0x53,0x56,0x57},generation_pre,generation_post,NULL},
 {"CampaignProgress::NextDay",0x1e540,15,{0x48,0x8b,0xc4,0x57,0x48,0x81,0xec,0x70,6,0,0,0x48,0x89,0x58,0x10},day_pre,day_post,NULL},
 {"CampaignProgress::AddRewardsToMap",0x1f5a0,11,{0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57},rewards_pre,NULL,NULL},
 {"GameGUI::Campaign_UpdateProgressPage",0x118ec0,16,{0x48,0x85,0xd2,0x0f,0x84,0x52,0x13,0,0,0x48,0x8b,0xc4,0x4c,0x89,0x40,0x18},render_pre,render_post,NULL}
};
DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *api,const DK2ML_PluginInfo *info) {
    (void)info;td_api=api;
    int version=api->GetGameVersion();
    if(version!=113) {
        api->Log("Unsupported Door Kickers 2 version %d; this build requires 113.",version);return 1;
    }
    if(GetModuleHandleW(L"DK2TourMissionMinimum.addon64")) {
        api->Log("The legacy DK2TourMissionMinimum ReShade add-on is also loaded. Remove it before using this module.");return 1;
    }
    void *symbol=api->ResolveSymbol("AddContent_ToD");if(!symbol) return 1;
    td_image=(unsigned char *)symbol-0x19480;
    IMAGE_DOS_HEADER dos;IMAGE_NT_HEADERS64 nt;
    if(!read_at(td_image,&dos,sizeof(dos)) || dos.e_magic!=IMAGE_DOS_SIGNATURE ||
       !read_at(td_image+dos.e_lfanew,&nt,sizeof(nt)) || nt.FileHeader.TimeDateStamp!=0x6b0b39d0 ||
       nt.OptionalHeader.SizeOfImage!=0x14c6000) return 1;
    /* Check every symbol and original byte before enabling any callbacks. */
    for(unsigned i=0;i<4;++i) {
        hooks[i].target=api->ResolveSymbol(hooks[i].name);
        if(hooks[i].target!=td_image+hooks[i].rva || memcmp(hooks[i].target,hooks[i].bytes,hooks[i].count)) {
            api->Log("Compatibility check failed: %s",hooks[i].name);return 1;
        }
    }
    if(memcmp(td_image+0x19910,expected,sizeof(expected)) || memcmp(td_image+0x194bd,capacity_original,sizeof(capacity_original))) return 1;
    td_filename=(TdFilename)api->ResolveSymbol("TOD_GetMapUniqueName");
    game_client=api->ResolveSymbol("g_pGameClient");
    find_map_index=api->ResolveSymbol("GameClient::GetMapIndexByFileName");
    get_map_by_index=api->ResolveSymbol("GameClient::GetMapByIndex");
    if(!td_filename || !game_client || !find_map_index || !get_map_by_index) return 1;
    td_rewards_original=(TdRewards)hooks[2].target;
    td_resolve=resolve_map;td_oversize_report=oversize;
    for(unsigned i=0;i<4;++i) {
        if(api->CreateSafeHook(hooks[i].target,hooks[i].pre,hooks[i].post,NULL)!=DK2ML_OK ||
           api->EnableHook(hooks[i].target)!=DK2ML_OK) goto fail;
    }
    if(!install_patches()) goto fail;
    api->Log("Ready v6.1.0 for Door Kickers 2 v1.13.");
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
