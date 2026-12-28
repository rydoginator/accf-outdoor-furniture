int cleanup_cache(Cache **cache) {
 Cache *c=*cache;if(!c)return 1;
 c->light_field=0;
 c->pointer_closing=1;c->pointer_tile=0;
 gpu_drain(c);
#ifdef OF_POINTER_DEBUG
 pointer_debug_cancel(c);
#endif
 if(pointer_box_registered(c))return 0;
 int all=1;
 for(int i=0;i<HNW_MAX;i++)hnw_release(c->hnw+i);
 special_audio_stop(c,FBE_INSTRUMENT);special_audio_stop(c,FBE_MUSIC_BOX);
 music_stop(c);music_extra_release(c);FURNITURE_MENU_HUD=0;c->music_menu_active=0;c->music_close_guard=0;c->rest_phase=0;c->rest_player=0;c->rest_tile=0;c->rest_sound_pending=0;
 if(c->motion_sound_initialized){motion_stop(c);FN(0x80010f4c,void(*)(void*,int))(c->motion_sound,0);c->motion_sound_initialized=0;}
 if(c->transfer_sound_initialized){
  FN(0x80010f4c,void(*)(void*,int))(c->transfer_sound,0);c->transfer_sound_initialized=0;
 }
 c->motion_audio_attempt=0;
 if(!tv_native_remove(c))all=0;
 else if(c->tv_sound[0]||c->tv_audio_buffer)tv_stop(c);
 if(c->tv_status){
  if(FN(0x8008605c,int(*)(void*))(c->tv_loader)){FN(0x80086000,void(*)(void*))(c->tv_loader);c->tv_file=0;c->tv_anim=0;if(FN(0x80085fac,int(*)(void*))(c->tv_loader))c->tv_status=0;else all=0;}else all=0;
 }
 FurnitureSlot**link=&c->furniture;
 while(*link){if(!slot_unload(c,link)){all=0;link=&(*link)->next;}}
 slot_diag(c);
 if(all && !FN(native_export(20),int(*)(void))())return 0;
 if(all&&!tv_archive_release(c))return 0;
 if(all) { if(c->gpu_matrices){FN(0x8043fed0,void(*)(void*))(c->gpu_matrices);c->gpu_matrices=0;} if(c->model_heap){FN(0x802ade28,void(*)(u32))(c->model_heap);c->model_heap=0;} native_ftr_unlink(c);slot_diag(0); FN(0x8043fed0,void(*)(void*))(c); *cache=0; }
 return all;
}
