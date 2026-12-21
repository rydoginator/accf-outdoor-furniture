.section .text.head,"ax"
.globl start
start:
 bl write_furniture_town
 b finished
 .long write_furniture_town-start
 .long load_furniture_data-start
 .long delete_furniture_data-start
 .long assessment_item-start
 .long bridge_scene_check-start
 .long bridge_children-start
 .long bridge_check_ftr-start
 .long bridge_check_talk-start
 .long bridge_tv_create-start
 .long bridge_init_pos-start
 .long bridge_init_switch-start
 .long bridge_save_switch-start
 .long bridge_put_units-start
 .long bridge_remove_units-start
 .long bridge_add_bg-start
 .long bridge_calc_bg-start
 .long bridge_remove_bg-start
 .long bridge_delete-start
 .long bridge_capacity-start
 .long bridge_request_switch-start
 .long native_bridge_consider-start
 .long native_bridge_tick-start
 .long native_bridge_tap-start
 .long native_bridge_preflight-start
 .long native_bridge_shutdown-start
 .long native_bridge_move-start
 .long bridge_bank_create-start
 .long bridge_bank_get-start
 .long bridge_bank_release-start
 .long native_bridge_pin-start
 .long native_bridge_interactable-start
 .long native_bridge_owned-start
 .long native_bridge_stream-start
 .long native_bridge_pose-start
 .long bridge_calc_model-start
 .long native_bridge_model_ready-start
 .long native_bridge_visible_entry-start
 .long bridge_audio_address-start
 .long bridge_audio_wave_address-start
 .long bridge_audio_stage-start
 .long native_bridge_audio_ready-start
 .long bridge_set_switch-start
 .long native_bridge_storage-start
 .long bridge_cannon_ground_stub-start
 .long native_bridge_display_file-start
 .long native_bridge_entry_priority-start
 .long native_bridge_unload_model-start
 .long native_bridge_transfer_task-start
 .long bridge_transfer_appear_item-start
 .long native_bridge_transfer_visual-start
 .long native_bridge_transfer_cell_free-start
 .long native_bridge_pickup_ready-start
 .long native_bridge_rotation_plan-start
 .long native_bridge_rotation_tile-start
 .long native_bridge_rotation_get-start
 .long native_bridge_transfer_busy-start
 /* Existing slot 52: structure foreground protection. Never renumber. */
 .if (. - start) != (24 + 52 * 4)
 .error "Sidecar export ABI changed before structure protection"
 .endif
 .long native_bridge_protect_structure-start
 /* Append new exports after all existing ones: slots 53 through 56. */
 .long bridge_stereo_init-start
 .long bridge_stereo_main-start
 .long bridge_stereo_delete-start
 .long bridge_bed_reject-start
 .long city_register_bg-start
 .long city_scene_attr-start
 .long city_pickup_field-start
 .long city_prepare_actions-start
 .long city_can_place-start
 .long city_npc_free-start
.section .text,"ax"
.globl bridge_cannon_ground_stub
bridge_cannon_ground_stub:
 /* executeOn keeps this in r30; r31 holds the projectile node ID. */
 mr 5,30
 b native_bridge_cannon_ground
.section .text.tail,"ax"
finished:
 .long 0
