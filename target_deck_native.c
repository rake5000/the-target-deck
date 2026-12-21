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
DK2ML_PLUGIN_MANIFEST(3,"THE TARGET DECK","6.2.4","Rake5000","",116);
static const DK2ML_API *td_api;
static unsigned char *td_image,*minimum_target,*minimum_thunk;
static unsigned char minimum_patch[sizeof(expected)];
static bool minimum_applied,capacity_applied,build115;
static const char *build_label="114-B";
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
/* 116 uses the four-byte R15D capacity adjustment and the R11D scheduler. */
static const unsigned char capacity_input_guard115[]={0x44,0x8b,0xb9,0xa4,0x00,0x00,0x00,0x4c,0x8b,0xe2,0x0f,0x29,0xb4,0x24,0x80,0x21,0x00,0x00};
static const unsigned char capacity_original115[]={0x41,0x83,0xc7,0x15};
static const unsigned char capacity_consumer_guard115[]={0x49,0x63,0xf7,0x48,0xf7,0xe6};
static const unsigned char stride_guard115[]={0xb8,0xd0,0x00,0x00,0x00,0x44,0x0f,0x29,0x8c,0x24,0x50,0x21,0x00,0x00,0x49,0x63,0xf7,0x48,0xf7,0xe6};
static const unsigned char result_stride_guard115[]={0xb8,0x60,0x02,0x00,0x00,0x48,0xf7,0xe6};
static const unsigned char maximum_guard115[]={0x44,0x8b,0x47,0x3c};
static const unsigned char count_store_guard115[]={0x44,0x89,0x5c,0x24,0x58};
static const unsigned char continuation_guard115[]={0x45,0x85,0xdb,0x0f,0x84,0x38,0x08,0x00,0x00,0x32,0xc0};
static const unsigned char mission_stride_guard115[]={0x48,0x69,0xd8,0xf0,0x00,0x00,0x00};
static const unsigned char filename_guard115[]={0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x48,0x81,0xec,0x40,0x04,0x00,0x00,0x44,0x8b,0xf2,0x48,0x8b,0xf9};
static const unsigned char lookup_guard115[]={0x40,0x53,0x55,0x56,0x57,0x48,0x83,0xec,0x28,0x8b,0xb9,0xd8,0xe2,0x0f,0x00,0x33,0xdb,0x48,0x8b,0xea,0x3b,0xdf,0x7d,0x21,0x48,0x8b,0xb1,0xd0,0xe2,0x0f,0x00,0x90};
static const unsigned char map_load_guard115[]={0x40,0x53,0x56,0x57,0x41,0x56,0x48,0x83,0xec,0x28,0x48,0x8b,0x05,0x8f,0x5b,0xfd,0x00,0x33,0xdb};
static const unsigned char pick_guard115[]={0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0x35,0xaa,0xd7,0xf3,0x00,0x41,0x8b,0xe8,0x44,0x8b,0xca};
static const unsigned char picker_call_guard115[]={0x8b,0x93,0xc8,0x00,0x00,0x00,0x48,0x8b,0x8b,0xc0,0x00,0x00,0x00,0x44,0x8b,0x84,0x37,0xa8,0x00,0x00,0x00,0xe8,0x47,0xd2,0x19,0x00,0x4c,0x8b,0xa5,0xe8,0x20,0x00,0x00,0x89,0x84,0x37,0xb8,0x00,0x00,0x00};
static const unsigned char picker_inline_guard115[]={0x45,0x85,0xdb,0x74,0x70,0x8d,0x85,0x25,0xbc,0x9f,0x25,0x33,0xd2,0x8b,0xc8,0xc1,0xe9,0x08,0x33,0xc8,0x81,0xc1,0xa4,0x1d,0xe3,0x68,0x8b,0xc1,0xc1,0xe0,0x08,0x33,0xc1,0x69,0xc8,0xe9,0xc4,0x56,0x1b,0x8b,0xc1,0xc1,0xe8,0x08,0x33,0xc1,0x41,0xf7,0xf3};
static const unsigned char reward_fields_guard115[]={0x8b,0x81,0x98,0x00,0x00,0x00,0x48,0x8b,0xf2,0x48,0x8b,0x5a,0x08,0x89,0x42,0x6c,0x8b,0x81,0x9c,0x00,0x00,0x00,0x89,0x42,0x70};
static const unsigned char render_progress_guard115[]={0x49,0x8b,0xf0};
static const unsigned char next_day_field_guard115[]={0x44,0x8b,0xb1,0x9c,0x00,0x00,0x00};
static const unsigned char capacity_patch115[]={0x41,0x83,0xc7,0x1c};
static bool guard_bytes(const char *name,uintptr_t rva,const unsigned char *want,size_t n) {
    const unsigned char *actual=td_image+rva;
    for(size_t i=0;i<n;++i) if(actual[i]!=want[i]) {
        td_api->Log("%s guard failed: %s RVA 0x%llx expected %02x actual %02x",
                    build_label,name,(unsigned long long)(rva+i),(unsigned)want[i],(unsigned)actual[i]);
        return false;
    }
    return true;
}
#define TD_GUARD(name,rva,bytes) guard_bytes(name,rva,bytes,sizeof(bytes))
static bool scheduler_guards(void) {
    if(build115) return TD_GUARD("allocation input",0x1833b,capacity_input_guard115) &&
               TD_GUARD("capacity",0x1834d,capacity_original115) &&
               TD_GUARD("capacity consumer",0x18373,capacity_consumer_guard115) &&
               TD_GUARD("map allocation stride",0x18365,stride_guard115) &&
               TD_GUARD("result allocation stride",0x18448,result_stride_guard115) &&
               TD_GUARD("configured maximum",0x1872f,maximum_guard115) &&
               TD_GUARD("initial count local",0x18794,count_store_guard115) &&
               TD_GUARD("minimum block",0x18799,expected115) &&
               TD_GUARD("minimum continuation",0x187ad,continuation_guard115) &&
               TD_GUARD("mission stride",0x18827,mission_stride_guard115);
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
/* Narrow, optional mapgen log routing. Research: dk2-symbol-checks
 * 78c4b94, handover/116/building-step-limit.md. Do not alter the limit,
 * terminal state, pending slot, retry loop or global error logger. */
static const unsigned char step_default[]={0x83,0x7f,0x5c,0x00,0x75,0x07,0xc7,0x47,0x5c,0x00,0x09,0x3d,0x00};
static const unsigned char step_compare115[]={0x45,0x3b,0xc1,0x7c,0x29};
static const unsigned char step_compare114[]={0x44,0x3b,0xc2,0x7c,0x3c};
static const unsigned char step_lea115[]={0x48,0x8d,0x0d,0xa8,0x9e,0x77,0x00};
static const unsigned char step_lea114[]={0x48,0x8d,0x0d,0x96,0x57,0x6d,0x00};
static const unsigned char step_original115[]={0xe8,0x43,0x95,0x1e,0x00};
static const unsigned char step_patch115[]={0xe8,0xb3,0x95,0x1e,0x00};
static const unsigned char step_original114[]={0x74,0x14};
static const unsigned char step_patch114[]={0xeb,0x14};
static const unsigned char step_dialog114[]={0xe8,0x4f,0x9e,0x1c,0x00};
static const unsigned char step_log114[]={0xe8,0x6b,0x9e,0x1c,0x00};
static const unsigned char step_failure115[]={0x41,0xc7,0x87,0x38,0x02,0x00,0x00,0x03,0x00,0x00,0x00};
static const unsigned char step_failure114[]={0xc7,0x85,0x38,0x02,0x00,0x00,0x03,0x00,0x00,0x00};
static const unsigned char step_log_nonmodal[]={0x33,0xd2};
static const char step_format[]="[Error][Mapgen] Generation hit the step limit (%d steps) on seed %u. Failing this building.\n";
static bool step_applied;
static uintptr_t step_rva(void) {return build115 ? 0x67968 : 0x6578a;}
static const unsigned char *step_before(void) {return build115 ? step_original115 : step_original114;}
static const unsigned char *step_after(void) {return build115 ? step_patch115 : step_patch114;}
static size_t step_size(void) {return build115 ? sizeof(step_original115) : sizeof(step_original114);}
static bool step_rel32(uintptr_t rva,const unsigned char *bytes,size_t n,uintptr_t target) {
    int32_t offset;memcpy(&offset,bytes+n-4,sizeof(offset));
    return (int64_t)rva+(int64_t)n+offset==(int64_t)target;
}
static bool step_guards(void) {
    uintptr_t format=build115 ? 0x7e1810 : 0x73af20;
    /* Same exact PE identity was established before this optional feature.
     * Resolve the two function names independently of the scheduler. */
    if(td_api->ResolveSymbol("ShapeGenerator::Step")!=td_image+(build115 ? 0x67930 : 0x65750) ||
       td_api->ResolveSymbol("Log::Write")!=td_image+(build115 ? 0x250f20 : 0x22f610)) return false;
    if(!guard_bytes("mapgen report literal",format,(const unsigned char *)step_format,sizeof(step_format)) ||
       !guard_bytes("mapgen original limit",build115 ? 0x68ae1 : 0x661d3,step_default,sizeof(step_default)) ||
       !guard_bytes("nonmodal logger",build115 ? 0x250f3b : 0x22f62b,step_log_nonmodal,sizeof(step_log_nonmodal))) return false;
    if(build115) {
        return guard_bytes("mapgen comparison",0x67955,step_compare115,sizeof(step_compare115)) &&
               guard_bytes("mapgen format reference",0x67961,step_lea115,sizeof(step_lea115)) &&
               guard_bytes("mapgen dialog call",0x67968,step_original115,sizeof(step_original115)) &&
               guard_bytes("mapgen failure store",0x6796d,step_failure115,sizeof(step_failure115)) &&
               step_rel32(0x67961,step_lea115,sizeof(step_lea115),format) &&
               step_rel32(0x67968,step_original115,sizeof(step_original115),0x250eb0) &&
               step_rel32(0x67968,step_patch115,sizeof(step_patch115),0x250f20);
    }
    return guard_bytes("mapgen comparison",0x65773,step_compare114,sizeof(step_compare114)) &&
           guard_bytes("mapgen format reference",0x65783,step_lea114,sizeof(step_lea114)) &&
           guard_bytes("mapgen dev-mode branch",0x6578a,step_original114,sizeof(step_original114)) &&
           guard_bytes("mapgen dialog call",0x6578c,step_dialog114,sizeof(step_dialog114)) &&
           guard_bytes("mapgen dialog failure store",0x65791,step_failure114,sizeof(step_failure114)) &&
           guard_bytes("mapgen nonmodal call",0x657a0,step_log114,sizeof(step_log114)) &&
           guard_bytes("mapgen nonmodal failure store",0x657a5,step_failure114,sizeof(step_failure114)) &&
           step_rel32(0x65783,step_lea114,sizeof(step_lea114),format) &&
           step_rel32(0x6578c,step_dialog114,sizeof(step_dialog114),0x22f5e0) &&
           step_rel32(0x657a0,step_log114,sizeof(step_log114),0x22f610) &&
           0x6578a+sizeof(step_patch114)+(int8_t)step_patch114[1]==0x657a0;
}
static void install_step_recovery(void) {
    if(!step_guards()) {
        td_api->Log("Mapgen step-limit recovery unavailable (%s guard mismatch); native dialog retained.",build_label);
        return;
    }
    if(!write_code(td_image+step_rva(),step_after(),step_size())) {
        td_api->Log("Mapgen step-limit recovery unavailable (write failed); native dialog retained.");
        return;
    }
    step_applied=true;
    td_api->Log("Mapgen step-limit recovery ready (%s): native 4000000-step failure and retry retained; report routed to game log only.",build_label);
}
static void restore_step_recovery(void) {
    if(step_applied && !memcmp(td_image+step_rva(),step_after(),step_size()))
        write_code(td_image+step_rva(),step_before(),step_size());
    step_applied=false;
}
static uintptr_t capacity_rva(void) {return build115 ? 0x1834d : 0x180a4;}
static const unsigned char *capacity_before(void) {return build115 ? capacity_original115 : capacity_original;}
static const unsigned char *capacity_after(void) {return build115 ? capacity_patch115 : capacity_patch;}
static size_t capacity_size(void) {return build115 ? sizeof(capacity_original115) : sizeof(capacity_original);}
static const unsigned char *minimum_before(void) {return build115 ? expected115 : expected;}
static void restore_patches(void) {
    restore_step_recovery();
    if(minimum_applied && !memcmp(minimum_target,minimum_patch,sizeof(expected))) write_code(minimum_target,minimum_before(),sizeof(expected));
    if(capacity_applied && !memcmp(td_image+capacity_rva(),capacity_after(),capacity_size())) write_code(td_image+capacity_rva(),capacity_before(),capacity_size());
    minimum_applied=capacity_applied=false;
    /* Executable storage remains allocated until exit in case a call is active. */
}
static bool install_patches(void) {
    minimum_target=td_image+(build115 ? 0x18799 : 0x184f5);
    if(!scheduler_guards()) return false;
    const unsigned char *code=build115 ? body115 : body;
    size_t code_size=build115 ? sizeof(body115) : sizeof(body);
    minimum_thunk=VirtualAlloc(NULL,code_size+14,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!minimum_thunk) return false;
    memcpy(minimum_thunk,code,code_size);jump_to(minimum_thunk+code_size,minimum_target+sizeof(expected));
    DWORD old;if(!VirtualProtect(minimum_thunk,code_size+14,PAGE_EXECUTE_READ,&old)) return false;
    FlushInstructionCache(GetCurrentProcess(),minimum_thunk,code_size+14);
    memset(minimum_patch,0x90,sizeof(expected));jump_to(minimum_patch,minimum_thunk);
    if(!write_code(td_image+capacity_rva(),capacity_after(),capacity_size())) return false;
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
    TdStructure *config=td_generation_begin_for_days(p,(TdStructure *)(uintptr_t)r->rdx,ctx,build115);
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
/* Native 1.14-B and 1.15 filename lookup traverses this same map pointer list.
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
typedef struct {
    const char *name;uintptr_t rva;int count;unsigned char bytes[20];DK2ML_PreFn pre;DK2ML_PostFn post;void *target;
} TdHook;
static TdHook hooks114[]={
 {"AddContent_ToD",0x18070,14,{0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,8,0x55,0x53,0x56,0x57},generation_pre,generation_post,NULL},
 {"CampaignProgress::NextDay",0x1e000,11,{0x48,0x8b,0xc4,0x53,0x48,0x81,0xec,0,5,0,0},day_pre,day_post,NULL},
 {"CampaignProgress::AddRewardsToMap",0x1ec20,15,{0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20},rewards_pre,NULL,NULL},
 {"GameGUI::Campaign_UpdateProgressPage",0x10e590,16,{0x48,0x85,0xd2,0x0f,0x84,0x4a,0x08,0,0,0x48,0x8b,0xc4,0x48,0x89,0x48,0x08},render_pre,render_post,NULL}
};
static TdHook hooks115[]={
 {"AddContent_ToD",0x18310,14,{0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08,0x55,0x53,0x56,0x57},generation_pre,generation_post,NULL},
 {"CampaignProgress::NextDay",0x1e320,11,{0x48,0x8b,0xc4,0x57,0x48,0x81,0xec,0x70,0x06,0x00,0x00},day_pre,day_post,NULL},
 {"CampaignProgress::AddRewardsToMap",0x1f400,12,{0x40,0x53,0x55,0x56,0x57,0x48,0x81,0xec,0x28,0x04,0x00,0x00},rewards_pre,NULL,NULL},
 {"GameGUI::Campaign_UpdateProgressPage",0x11e1c0,20,{0x48,0x85,0xd2,0x0f,0x84,0x22,0x0e,0x00,0x00,0x48,0x8b,0xc4,0x48,0x89,0x50,0x10,0x48,0x89,0x48,0x08},render_pre,render_post,NULL}
};
DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *api,const DK2ML_PluginInfo *info) {
    (void)info;td_api=api;
    int version=api->GetGameVersion();
    if(version!=114 && version!=116) {
        api->Log("Unsupported Door Kickers 2 version %d; requires exact 114-B or 116.",version);return 1;
    }
    build115=version==116;build_label=build115 ? "116" : "114-B";
    TdHook *hooks=build115 ? hooks115 : hooks114;
    if(GetModuleHandleW(L"DK2TourMissionMinimum.addon64")) {
        api->Log("The legacy DK2TourMissionMinimum ReShade add-on is also loaded. Remove it before using this module.");return 1;
    }
    void *symbol=api->ResolveSymbol("AddContent_ToD");if(!symbol) {api->Log("%s: AddContent_ToD missing.",build_label);return 1;}
    td_image=(unsigned char *)symbol-hooks[0].rva;
    IMAGE_DOS_HEADER dos;IMAGE_NT_HEADERS64 nt;
    if(!read_at(td_image,&dos,sizeof(dos)) || dos.e_magic!=IMAGE_DOS_SIGNATURE ||
       dos.e_lfanew<=0 || dos.e_lfanew>0x1000 ||
       !read_at(td_image+dos.e_lfanew,&nt,sizeof(nt)) || nt.Signature!=IMAGE_NT_SIGNATURE ||
       nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
       nt.FileHeader.TimeDateStamp!=(build115 ? 0x6b297a2eu : 0x6b0fe9fcu) ||
       nt.OptionalHeader.SizeOfImage!=(build115 ? 0x1569000u : 0x14a5000u)) {
        api->Log("Unsupported executable identity; Target Deck requires exact DK2 %s.",build_label);return 1;
    }
    /* Check every symbol and original byte before enabling any callbacks. */
    for(unsigned i=0;i<4;++i) {
        hooks[i].target=api->ResolveSymbol(hooks[i].name);
        if(hooks[i].target!=td_image+hooks[i].rva) {
            api->Log("%s symbol address mismatch: %s expected %p actual %p",build_label,hooks[i].name,td_image+hooks[i].rva,hooks[i].target);return 1;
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
        {"TOD_GetMapUniqueName",(void *)td_filename,build115 ? 0x17f70 : 0x17ca0},
        {"g_pGameClient",(void *)game_client,build115 ? 0x10f1df0 : 0x1039c60},
        {"GameClient::GetMapIndexByFileName",(void *)find_map_index,build115 ? 0x195ad0 : 0x17f700},
        {"Campaign_GetOrCreateMapIndex",(void *)get_or_create_campaign_map_index,build115 ? 0x11c250 : 0x10c0d0},
        {"RandomMap_PickEnemyGroup",(void *)td_pick_group,build115 ? 0x1b5e40 : 0x19deb0}
    };
    for(unsigned i=0;i<sizeof(bindings)/sizeof(bindings[0]);++i) if(bindings[i].ptr!=td_image+bindings[i].rva) {
        api->Log("%s symbol address mismatch: %s expected %p actual %p",build_label,bindings[i].name,td_image+bindings[i].rva,bindings[i].ptr);return 1;
    }
    if(build115) {
        if(!(TD_GUARD("filename generator",0x17f70,filename_guard115) &&
               TD_GUARD("map list lookup",0x195ad0,lookup_guard115) &&
               TD_GUARD("campaign map loader",0x11c250,map_load_guard115) &&
               TD_GUARD("enemy picker",0x1b5e40,pick_guard115) &&
               TD_GUARD("enemy picker call",0x18bdf,picker_call_guard115) &&
               TD_GUARD("enemy picker inline selection",0x1b5ed0,picker_inline_guard115) &&
               TD_GUARD("reward fields",0x1f40c,reward_fields_guard115) &&
               TD_GUARD("render progress parameter",0x11e1ea,render_progress_guard115) &&
               TD_GUARD("next day field",0x1e376,next_day_field_guard115))) return 1;
    } else if(!TD_GUARD("filename generator",0x17ca0,filename_guard) ||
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
           api->EnableHook(hooks[i].target)!=DK2ML_OK) {api->Log("%s hook installation failed: %s",build_label,hooks[i].name);goto fail;}
    }
    if(!install_patches()) goto fail;
    install_step_recovery();
    if(build115) api->Log("Ready v6.2.4 for Door Kickers 2 v1.16. Exact build 116.");
    else api->Log("Ready v6.2.4 for Door Kickers 2 v1.14. Exact build 114-B.");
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
