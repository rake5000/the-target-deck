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
DK2ML_PLUGIN_MANIFEST(3,"THE TARGET DECK","6.0.1","Rake5000","",112);
static const DK2ML_API *td_api;
static unsigned char *td_image,*minimum_target,*minimum_thunk;
static unsigned char minimum_patch[20];
static bool minimum_applied,capacity_applied;
static const unsigned char capacity_original[3]={0x83,0xc0,0x15};
static const unsigned char capacity_patch[3]={0x83,0xc0,0x1c};
static bool write_code(void *at,const void *data,SIZE_T count) {
    DWORD old,ignored;if(!VirtualProtect(at,count,PAGE_EXECUTE_READWRITE,&old)) return false;
    memcpy(at,data,count);VirtualProtect(at,count,old,&ignored);FlushInstructionCache(GetCurrentProcess(),at,count);return true;
}
static void restore_patches(void) {
    if(minimum_applied && !memcmp(minimum_target,minimum_patch,20)) write_code(minimum_target,expected,20);
    if(capacity_applied && !memcmp(td_image+0x17a84,capacity_patch,3)) write_code(td_image+0x17a84,capacity_original,3);
    minimum_applied=capacity_applied=false;
    /* Executable storage remains allocated until exit in case a call is active. */
}
static bool install_patches(void) {
    minimum_target=td_image+0x17ed0;
    if(memcmp(minimum_target,expected,20) || memcmp(td_image+0x17a84,capacity_original,3)) return false;
    minimum_thunk=VirtualAlloc(NULL,sizeof(body)+14,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!minimum_thunk) return false;
    memcpy(minimum_thunk,body,sizeof(body));jump_to(minimum_thunk+sizeof(body),minimum_target+20);
    DWORD old;if(!VirtualProtect(minimum_thunk,sizeof(body)+14,PAGE_EXECUTE_READ,&old)) return false;
    FlushInstructionCache(GetCurrentProcess(),minimum_thunk,sizeof(body)+14);
    memset(minimum_patch,0x90,20);jump_to(minimum_patch,minimum_thunk);
    if(!write_code(td_image+0x17a84,capacity_patch,3)) return false;
    capacity_applied=true;
    if(!write_code(minimum_target,minimum_patch,20)) {restore_patches();return false;}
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
static void *resolve_map(const char *file) {
    typedef int (*Find)(const char *);int index=((Find)(td_image+0x10c4c0))(file);
    unsigned char *manager=*(unsigned char **)(td_image+0xff0ea8);
    if(!manager || index<0) return NULL;
    uint32_t count;memcpy(&count,manager+0xfe2b8,4);if((uint32_t)index>=count) return NULL;
    void **maps;memcpy(&maps,manager+0xfe2b0,8);return maps[index];
}
static void oversize(const char *file,int width,int height) {
    static bool reported;if(reported) return;reported=true;
    td_api->Log("Excluded generated terrain %dx%d above 1024m2: %s",width,height,file);
}
static struct {
    const char *name;uintptr_t rva;int count;unsigned char bytes[16];DK2ML_PreFn pre;DK2ML_PostFn post;void *target;
} hooks[]={
 {"AddContent_ToD",0x17a50,14,{0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,8,0x55,0x53,0x56,0x57},generation_pre,generation_post,NULL},
 {"CampaignProgress::NextDay",0x1ce30,15,{0x48,0x8b,0xc4,0x53,0x48,0x81,0xec,0,5,0,0,0x48,0x89,0x68,8},day_pre,day_post,NULL},
 {"CampaignProgress::AddRewardsToMap",0x1da40,15,{0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20},rewards_pre,NULL,NULL},
 {"Campaign_UpdateProgress_ToD",0x10d330,16,{0x40,0x53,0x55,0x56,0x41,0x55,0x48,0x83,0xec,0x48,0x4c,0x8b,0xea,0x49,0x8b,0xd8},render_pre,render_post,NULL}
};
DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *api,const DK2ML_PluginInfo *info) {
    (void)info;td_api=api;
    if(api->GetGameVersion()!=112 || GetModuleHandleW(L"DK2TourMissionMinimum.addon64")) {
        api->Log("Unsupported game or legacy ReShade add-on loaded. Restart with only the native module.");return 1;
    }
    void *symbol=api->ResolveSymbol("AddContent_ToD");if(!symbol) return 1;
    td_image=(unsigned char *)symbol-0x17a50;
    IMAGE_DOS_HEADER dos;IMAGE_NT_HEADERS64 nt;
    if(!read_at(td_image,&dos,sizeof(dos)) || dos.e_magic!=IMAGE_DOS_SIGNATURE ||
       !read_at(td_image+dos.e_lfanew,&nt,sizeof(nt)) || nt.FileHeader.TimeDateStamp!=0x68cb9cfb ||
       nt.OptionalHeader.SizeOfImage!=0x1476000) return 1;
    /* Check every symbol and original byte before enabling any callbacks. */
    for(unsigned i=0;i<4;++i) {
        hooks[i].target=api->ResolveSymbol(hooks[i].name);
        if(hooks[i].target!=td_image+hooks[i].rva || memcmp(hooks[i].target,hooks[i].bytes,hooks[i].count)) {
            api->Log("Compatibility check failed: %s",hooks[i].name);return 1;
        }
    }
    if(memcmp(td_image+0x17ed0,expected,20) || memcmp(td_image+0x17a84,capacity_original,3)) return 1;
    td_filename=(TdFilename)(td_image+0x17680);
    td_rewards_original=(TdRewards)hooks[2].target;
    td_resolve=resolve_map;td_oversize_report=oversize;
    for(unsigned i=0;i<4;++i) {
        if(api->CreateSafeHook(hooks[i].target,hooks[i].pre,hooks[i].post,NULL)!=DK2ML_OK ||
           api->EnableHook(hooks[i].target)!=DK2ML_OK) goto fail;
    }
    if(!install_patches()) goto fail;
    api->Log("Ready v6.0.1: continuation placement fixed; actual daily schedule minimum enforced; Target Deck policies preserved.");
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
