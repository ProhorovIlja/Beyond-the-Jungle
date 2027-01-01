#ifndef BTJ_NATIVE_CAMERA_BINDING_H
#define BTJ_NATIVE_CAMERA_BINDING_H
/* Native camera selection and follow bindings. All math and trigger
 * evaluation are performed by the original guest functions. */
typedef struct {
    uint32_t level,target,target_return,follow,follow_return,current_yaw,current_pitch,current_distance,center_x,center_z,mode,origin;
    const char *target_sha,*follow_sha;
} NativeCameraBinding;
#include "btj_native_camera_binding_contract.h"
typedef struct {
    uint32_t target_yaw,target_pitch,target_distance,yaw,pitch,distance,cx,cz,ox,oy,oz,mode;
} NativeCameraState;
static void native_camera_capture(const NativeActorRuntimeContract *d,NativeCameraState *o) {
    const NativeCameraBinding *c=&native_camera_bindings[d->level-1u];
    *o=(NativeCameraState){native_stage_read(d,0x740u),native_stage_read(d,0x744u),native_stage_read(d,0x150u),
        psx_mod_read_half(d->gp+c->current_yaw),psx_mod_read_half(d->gp+c->current_pitch),psx_mod_read_word(d->gp+c->current_distance),
        psx_mod_read_word(d->gp+c->center_x),psx_mod_read_word(d->gp+c->center_z),psx_mod_read_word(c->origin),psx_mod_read_word(c->origin+4u),psx_mod_read_word(c->origin+8u),psx_mod_read_word(d->gp+c->mode)};
}
static void native_camera_project(const NativeActorRuntimeContract *d,const NativeCameraState *o) {
    const NativeCameraBinding *c=&native_camera_bindings[d->level-1u];
    native_stage_write(d,0x740u,o->target_yaw);native_stage_write(d,0x744u,o->target_pitch);native_stage_write(d,0x150u,o->target_distance);
    psx_mod_write_half(d->gp+c->current_yaw,(uint16_t)o->yaw);psx_mod_write_half(d->gp+c->current_pitch,(uint16_t)o->pitch);
    psx_mod_write_word(d->gp+c->current_distance,o->distance);psx_mod_write_word(d->gp+c->center_x,o->cx);psx_mod_write_word(d->gp+c->center_z,o->cz);
    psx_mod_write_word(c->origin,o->ox);psx_mod_write_word(c->origin+4u,o->oy);psx_mod_write_word(c->origin+8u,o->oz);psx_mod_write_word(d->gp+c->mode,o->mode);
}
static int native_camera_original(CPUState *cpu,const NativeActorRuntimeContract *d,NativeCameraState *o,uint64_t *cycles) {
    const NativeCameraBinding *c=&native_camera_bindings[d->level-1u];uint64_t t=0,f=0;int tc=0,fc=0;
    if(!cpu||cpu->gpr[28]!=d->gp||!identity(c->target,c->target_sha)||!identity(c->follow,c->follow_sha))return 0;
    (void)psx_mod_call_guest_uncharged_counted(cpu,c->target,c->target_return,0,0,0,0,400000u,&tc,&t);
    (void)psx_mod_call_guest_uncharged_counted(cpu,c->follow,c->follow_return,0,0,0,0,800000u,&fc,&f);
    *cycles+=t+f;native_camera_capture(d,o);
    return !tc&&!fc&&t&&f&&o->target_distance>0&&o->target_distance<=32767u&&o->distance>0&&o->distance<=32767u;
}
#endif
