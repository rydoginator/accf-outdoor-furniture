.section .text.head,"ax"
.globl start
/* Overlay header: magic, cache pointer, then helper offsets relative to start. */
start:
 b entry
 .long 0x4f465452
 .long cleanup_cache-start
cache:
 .long 0
 .long resolve_furniture-start
 .long validate_placement-start
 .long rotate_furniture-start
 .long pickup_anchor-start
 .long tv_tick-start
 .long grab_calc_move-start
 .long grab_bg_check-start
 .long music_select-start
 .long music_current-start
 .long bed_scene_context_stub-start
 .long native_bed_wait_stub-start
 .long native_place_menu-start
 .long native_design_place-start
 .long native_design_original-start
 .long native_pickup_stub-start
 .long native_pickup_original-start
 .long native_bubble_stub-start
 .long table_motion-start
 .long table_budget-start
 .long transfer_audio_ready-start
 .long furniture_light_import-start
 .long light_properties-start
 .include "light_properties.inc"
entry:
 # Only Draw1Mat1Shp called by the outdoor field entry renderer.
 mflr 11
 lwz 12,-16(11)
 lis 0,0x38e0
 ori 0,0,0
 cmpw 12,0
 bne vanilla_near
 lwz 12,-12(11)
 lis 0,0x3900
 cmpw 12,0
 bne vanilla_near
 lwz 12,-24(11)
 lis 0,0x93a1
 ori 0,0,0x0028
 cmpw 12,0
 bne vanilla_near
 lwz 12,4(11)
 lis 0,0xc01e
 ori 0,0,0x0038
 cmpw 12,0
 bne vanilla_near
 lhz 12,0x4a(30)
 cmplwi 12,0x9000
 blt vanilla_near
 cmplwi 12,0xcfff
 bgt vanilla_near
 andi. 0,12,3
 cmpwi 0,3
 bne vanilla_near
 stwu 1,-80(1)
 stw 11,84(1)
 stw 3,40(1)
 stw 4,44(1)
 stw 5,48(1)
 stw 6,52(1)
 stw 7,56(1)
 stw 8,60(1)
 stw 9,64(1)
 stw 10,68(1)
 mr 4,12
 mr 7,30
 mr 8,11
 lwz 6,-9836(13)
 bl 1f
1: mflr 3
 addi 3,3,cache-1b
 bl draw_furniture
 cmpwi 3,0
 beq no_table
 mr 3,30
 mr 4,25
 lwz 5,84(1)
 lis 12,0x8080
 ori 12,12,0x0240
 lwz 0,292(12)
 add 0,0,12
 mtctr 0
 bctrl
 li 3,1
no_table:
 cmpwi 3,0
 lwz 0,84(1)
 mtlr 0
 lwz 3,40(1)
 lwz 4,44(1)
 lwz 5,48(1)
 lwz 6,52(1)
 lwz 7,56(1)
 lwz 8,60(1)
 lwz 9,64(1)
 lwz 10,68(1)
 addi 1,1,80
 beq vanilla_near
 blr
vanilla_near:
 b vanilla
bed_scene_context_stub:
 stwu 1,-32(1)
 mflr 0
 stw 0,36(1)
 mr 4,3
 mr 5,28 # original timingA keeps the callback in r28
 bl 2f
2: mflr 3
 addi 3,3,cache-2b
 bl bed_scene_context
 lwz 0,36(1)
 mtlr 0
 addi 1,1,32
 blr
native_bed_wait_stub:
 stwu 1,-32(1)
 mflr 0
 stw 0,36(1)
 mr 4,3
 bl 3f
3: mflr 3
 addi 3,3,cache-3b
 bl native_bed_wait
 lwz 0,36(1)
 mtlr 0
 addi 1,1,32
 blr
native_pickup_stub:
 stwu 1,-32(1)
 mflr 0
 stw 0,36(1)
 mr 4,3
 bl 4f
4: mflr 3
 addi 3,3,cache-4b
 bl native_pickup
 lwz 0,36(1)
 mtlr 0
 addi 1,1,32
 blr
native_bubble_stub:
 stwu 1,-32(1)
 mflr 0
 stw 0,36(1)
 mr 4,3
 mr 5,29 # updateObjBalloon retains this in r29
 bl 5f
5: mflr 3
 addi 3,3,cache-5b
 bl native_bubble
 lwz 0,36(1)
 mtlr 0
 addi 1,1,32
 blr
.section .text.tail,"ax"
native_pickup_original:
 stwu 1,-48(1)
 .long 0 # patched to original player text+256B8
native_design_original:
 stwu 1,-32(1)
 .long 0 # patched to the original REL134 text+2548
vanilla:
 stwu 1,-608(1)
 .long 0
