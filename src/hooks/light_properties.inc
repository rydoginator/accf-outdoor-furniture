# BITM base ID, local emitter centre (model units), half-intensity
# distance, RGB and animation offset. Zero RGB selects the independent flame curve.
# Centres use MDL0 lp_m/fr_m/tk_m position bounds plus joint translations.
# Tints are brightness-weighted texture samples over the emitter UV bounds.
# Stock indoor light is shared, so point ranges are estimates. Keep sorted.
.p2align 2
light_properties:
 .short 2507 # exotic lamp
 .byte 0,27,0,52,246,209,61,0
 .short 2536 # regal lamp
 .byte 0,31,0,56,232,226,207,0
 .short 2549 # blue dresser
 .byte 0,45,0,68,85,116,134,0
 .short 2556 # cabana lamp
 .byte 0,49,0,72,128,99,55,0
 .short 2567 # green lamp
 .byte 0,29,0,54,101,155,92,0
 .short 2589 # modern lamp
 .byte 0,18,0,44,157,155,179,0
 .short 2609 # lovely lamp
 .byte 0,24,0,50,240,104,128,0
 .short 2619 # robo-lamp
 .byte 0,52,0,75,152,192,172,0
 .short 2629 # snowman lamp
 .byte 0,35,0,60,227,244,240,0
 .short 2637 # mush lamp
 .byte 0,46,0,69,190,233,199,0
 .short 2638 # mush stand
 .byte -20,43,0,67,254,144,0,0
 .short 2649 # Pave lamp
 .byte 0,51,0,74,13,116,139,0
 .short 2659 # egg lamp
 .byte 0,16,0,42,162,232,204,0
 .short 2669 # spooky lamp
 .byte 0,26,0,51,248,85,17,0
 .short 2679 # harvest lamp
 .byte 0,13,0,40,222,108,160,0
 .short 2689 # Jingle lamp
 .byte 0,44,0,68,199,99,92,0
 .short 2699 # princess lamp
 .byte 0,28,0,53,194,186,136,0
 .short 2709 # Gracie lamp
 .byte 0,48,0,71,30,113,179,0
 .short 2718 # sweets lamp
 .byte 0,24,0,50,189,176,150,0
 .short 2719 # sweets minilamp
 .byte 0,17,0,43,230,157,77,0
 .short 2729 # gorgeous lamp
 .byte 0,36,0,60,148,78,39,0
 .short 2749 # flying saucer
 .byte 0,9,0,34,150,221,242,0
 .short 2788 # barbecue
 .byte -1,24,2,40,0,0,0,(coal_frames-.-1)/2
 .short 2791 # tiki torch
 .byte 0,56,0,66,0,0,0,0
 .short 2866 # siphon
 .byte -2,6,0,21,0,0,0,0
 .short 2888 # blue lava lamp
 .byte 0,28,0,53,90,228,255,0
 .short 2889 # purple lava lamp
 .byte 0,28,0,53,252,108,255,0
 .short 2890 # green lava lamp
 .byte 0,28,0,53,111,210,29,0
 .short 2894 # hibachi
 .byte 0,20,0,32,0,0,0,(brazier_frames-.-1)/2
 .short 2896 # paper lantern
 .byte 0,14,0,41,218,165,102,0
 .short 2909 # tall lantern
 .byte 0,45,0,51,239,239,189,0
 .short 3032 # lantern
 .byte -2,16,2,42,252,233,204,0
 .short 3034 # campfire
 .byte 0,13,-2,62,0,0,0,0
 .short 3035 # bonfire
 .byte 0,30,-1,96,0,0,0,0
 .short 3077 # potbelly stove
 .byte 0,20,10,36,0,0,0,0
 .short 3078 # space heater
 .byte 0,25,5,31,0,0,0,0
 .short 3079 # fireplace
 .byte 0,12,4,57,0,0,0,0
 .short 3111 # barber's pole
 .byte 0,30,0,36,239,239,189,0
 .short 3141 # candle
 .byte 0,27,1,28,0,0,0,0
 .short 3142 # mini-lamp
 .byte 5,14,5,41,179,183,185,0
 .short 3143 # desk light
 .byte 5,16,5,42,230,202,167,0
 .short 3144 # table lamp
 .byte 0,20,0,46,210,195,173,0
 .short 3156 # starman
 .byte 0,20,0,35,255,221,79,(star_frames-.-1)/2
 .short 3160 # fire bar
 .byte 0,40,0,48,0,0,0,0
 .short 3172 # birthday cake
 .byte 0,18,-5,29,0,0,0,0
 .short 3177 # big festive tree
 .byte 0,42,0,60,239,218,171,0
 .short 3178 # festive tree
 .byte 0,28,0,44,239,218,171,0
 .short 3180 # festive candle
 .byte 0,32,0,43,0,0,0,0
 .short 0
 .byte 0,24,0,48,239,239,189,0
# Halfword offsets from the end of a profile. Sample the actor's frame,
# including the loop endpoint. A leading byte bounds each track.
# Ftr288 PAT0 coal palettes at 0/8/10/20/22/24/26. Relative brightness.
coal_frames:
 .byte 41,255,255,255,255,255,255,255,255,251,251,255,255,255,255,255,255,255,255,255,255,251,251,255,255,251,251,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255
 .p2align 1
# Ftr394 CLR0, material alpha.
brazier_frames:
 .byte 20,224,224,227,230,234,239,244,248,251,254,255,254,251,248,244,239,234,230,227,224,224
# Ftr656 PAT0 LP texture palette samples, one RGB key every eight frames.
star_frames:
 .byte 32,255,174,0,255,219,0,255,174,0,241,235,0,255,174,0
.p2align 2
