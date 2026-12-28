#ifndef OF_REGIONAL_CALLS_H
#define OF_REGIONAL_CALLS_H
/* Legacy call IDs select resolved slots. Computed pointers already contain live addresses. */
#define OF_NATIVE_SLOT(i) (((const volatile unsigned *)0x80770e00u)[i])
/* Appended call_city_* targets. Existing native slot numbers stay stable. */
#define CITY_D_FD_BASE_C_CAN_NPC_PUT_ITEM OF_NATIVE_SLOT(183)
#define CITY_D_FD_BASE_C_REGISTER_BG OF_NATIVE_SLOT(184)
#define CITY_D_NPC_GET_ACTOR_ON_UNIT OF_NATIVE_SLOT(187)
#define CITY_D_NPC_CAN_PUT_ITEM_ON_UNIT OF_NATIVE_SLOT(186)
#define CITY_D_SCENE_IS_SCENE_ATTR OF_NATIVE_SLOT(188)
#define CITY_D_FIELD_C_CREATE OF_NATIVE_SLOT(185)
/* Sorted call_light_* entries, appended after the city calls. */
#define LIGHT_CLOUDY OF_NATIVE_SLOT(189)
#define LIGHT_POINT OF_NATIVE_SLOT(190)
#define LIGHT_CLOSED OF_NATIVE_SLOT(191)
#define LIGHT_CAMERA OF_NATIVE_SLOT(192)
#define LIGHT_SETTING OF_NATIVE_SLOT(193)
#define LIGHT_SWITCH OF_NATIVE_SLOT(194)
#define OF_NATIVE(a) (__builtin_constant_p(a) ? (\
    (unsigned)(a) == 0x80004338u ? OF_NATIVE_SLOT(0) : \
    (unsigned)(a) == 0x8000443cu ? OF_NATIVE_SLOT(1) : \
    (unsigned)(a) == 0x8000be34u ? OF_NATIVE_SLOT(2) : \
    (unsigned)(a) == 0x8000bf3cu ? OF_NATIVE_SLOT(3) : \
    (unsigned)(a) == 0x8000f828u ? OF_NATIVE_SLOT(4) : \
    (unsigned)(a) == 0x80010f1cu ? OF_NATIVE_SLOT(5) : \
    (unsigned)(a) == 0x80010f4cu ? OF_NATIVE_SLOT(6) : \
    (unsigned)(a) == 0x80010fa4u ? OF_NATIVE_SLOT(7) : \
    (unsigned)(a) == 0x80010ff8u ? OF_NATIVE_SLOT(8) : \
    (unsigned)(a) == 0x8001101cu ? OF_NATIVE_SLOT(9) : \
    (unsigned)(a) == 0x8001104cu ? OF_NATIVE_SLOT(10) : \
    (unsigned)(a) == 0x800110a4u ? OF_NATIVE_SLOT(11) : \
    (unsigned)(a) == 0x800110acu ? OF_NATIVE_SLOT(12) : \
    (unsigned)(a) == 0x800110ecu ? OF_NATIVE_SLOT(13) : \
    (unsigned)(a) == 0x800110f0u ? OF_NATIVE_SLOT(14) : \
    (unsigned)(a) == 0x80011100u ? OF_NATIVE_SLOT(15) : \
    (unsigned)(a) == 0x80011130u ? OF_NATIVE_SLOT(16) : \
    (unsigned)(a) == 0x80011188u ? OF_NATIVE_SLOT(17) : \
    (unsigned)(a) == 0x8001118cu ? OF_NATIVE_SLOT(18) : \
    (unsigned)(a) == 0x800111ccu ? OF_NATIVE_SLOT(19) : \
    (unsigned)(a) == 0x800111d0u ? OF_NATIVE_SLOT(20) : \
    (unsigned)(a) == 0x800111d4u ? OF_NATIVE_SLOT(21) : \
    (unsigned)(a) == 0x80011204u ? OF_NATIVE_SLOT(22) : \
    (unsigned)(a) == 0x8001125cu ? OF_NATIVE_SLOT(23) : \
    (unsigned)(a) == 0x80011264u ? OF_NATIVE_SLOT(24) : \
    (unsigned)(a) == 0x800112b4u ? OF_NATIVE_SLOT(25) : \
    (unsigned)(a) == 0x800112b8u ? OF_NATIVE_SLOT(26) : \
    (unsigned)(a) == 0x800115bcu ? OF_NATIVE_SLOT(27) : \
    (unsigned)(a) == 0x80011b3cu ? OF_NATIVE_SLOT(28) : \
    (unsigned)(a) == 0x80011ba4u ? OF_NATIVE_SLOT(29) : \
    (unsigned)(a) == 0x80011bb8u ? OF_NATIVE_SLOT(30) : \
    (unsigned)(a) == 0x80011c08u ? OF_NATIVE_SLOT(31) : \
    (unsigned)(a) == 0x80011c50u ? OF_NATIVE_SLOT(32) : \
    (unsigned)(a) == 0x80011cd0u ? OF_NATIVE_SLOT(33) : \
    (unsigned)(a) == 0x80073158u ? OF_NATIVE_SLOT(34) : \
    (unsigned)(a) == 0x80074974u ? OF_NATIVE_SLOT(35) : \
    (unsigned)(a) == 0x80075d3cu ? OF_NATIVE_SLOT(36) : \
    (unsigned)(a) == 0x80081a68u ? OF_NATIVE_SLOT(37) : \
    (unsigned)(a) == 0x800829d4u ? OF_NATIVE_SLOT(38) : \
    (unsigned)(a) == 0x80082f30u ? OF_NATIVE_SLOT(39) : \
    (unsigned)(a) == 0x80085e8cu ? OF_NATIVE_SLOT(40) : \
    (unsigned)(a) == 0x80085ef4u ? OF_NATIVE_SLOT(41) : \
    (unsigned)(a) == 0x80085facu ? OF_NATIVE_SLOT(42) : \
    (unsigned)(a) == 0x80086000u ? OF_NATIVE_SLOT(43) : \
    (unsigned)(a) == 0x8008605cu ? OF_NATIVE_SLOT(44) : \
    (unsigned)(a) == 0x80086dd0u ? OF_NATIVE_SLOT(45) : \
    (unsigned)(a) == 0x80086e00u ? OF_NATIVE_SLOT(46) : \
    (unsigned)(a) == 0x80086e20u ? OF_NATIVE_SLOT(47) : \
    (unsigned)(a) == 0x8008c850u ? OF_NATIVE_SLOT(48) : \
    (unsigned)(a) == 0x8008c970u ? OF_NATIVE_SLOT(49) : \
    (unsigned)(a) == 0x8008cee4u ? OF_NATIVE_SLOT(50) : \
    (unsigned)(a) == 0x8008d3a0u ? OF_NATIVE_SLOT(51) : \
    (unsigned)(a) == 0x800a658cu ? OF_NATIVE_SLOT(52) : \
    (unsigned)(a) == 0x800b63ecu ? OF_NATIVE_SLOT(53) : \
    (unsigned)(a) == 0x800ba888u ? OF_NATIVE_SLOT(54) : \
    (unsigned)(a) == 0x800c1ca8u ? OF_NATIVE_SLOT(55) : \
    (unsigned)(a) == 0x800c24ccu ? OF_NATIVE_SLOT(56) : \
    (unsigned)(a) == 0x800c27e0u ? OF_NATIVE_SLOT(57) : \
    (unsigned)(a) == 0x800c2998u ? OF_NATIVE_SLOT(58) : \
    (unsigned)(a) == 0x800c2b34u ? OF_NATIVE_SLOT(59) : \
    (unsigned)(a) == 0x800c303cu ? OF_NATIVE_SLOT(60) : \
    (unsigned)(a) == 0x800c3b40u ? OF_NATIVE_SLOT(61) : \
    (unsigned)(a) == 0x800c3d30u ? OF_NATIVE_SLOT(62) : \
    (unsigned)(a) == 0x800c4054u ? OF_NATIVE_SLOT(63) : \
    (unsigned)(a) == 0x800c43b8u ? OF_NATIVE_SLOT(64) : \
    (unsigned)(a) == 0x800d2a50u ? OF_NATIVE_SLOT(65) : \
    (unsigned)(a) == 0x800d2accu ? OF_NATIVE_SLOT(66) : \
    (unsigned)(a) == 0x800d2b78u ? OF_NATIVE_SLOT(67) : \
    (unsigned)(a) == 0x800d2bd4u ? OF_NATIVE_SLOT(68) : \
    (unsigned)(a) == 0x800d2cacu ? OF_NATIVE_SLOT(69) : \
    (unsigned)(a) == 0x800d2e5cu ? OF_NATIVE_SLOT(70) : \
    (unsigned)(a) == 0x800d2f3cu ? OF_NATIVE_SLOT(71) : \
    (unsigned)(a) == 0x800d332cu ? OF_NATIVE_SLOT(72) : \
    (unsigned)(a) == 0x800d34c4u ? OF_NATIVE_SLOT(73) : \
    (unsigned)(a) == 0x800dcf58u ? OF_NATIVE_SLOT(74) : \
    (unsigned)(a) == 0x800fa6fcu ? OF_NATIVE_SLOT(75) : \
    (unsigned)(a) == 0x800fa704u ? OF_NATIVE_SLOT(76) : \
    (unsigned)(a) == 0x800fa714u ? OF_NATIVE_SLOT(77) : \
    (unsigned)(a) == 0x800fa748u ? OF_NATIVE_SLOT(78) : \
    (unsigned)(a) == 0x800fa754u ? OF_NATIVE_SLOT(79) : \
    (unsigned)(a) == 0x800fa76cu ? OF_NATIVE_SLOT(80) : \
    (unsigned)(a) == 0x800fbc7cu ? OF_NATIVE_SLOT(81) : \
    (unsigned)(a) == 0x801017b8u ? OF_NATIVE_SLOT(82) : \
    (unsigned)(a) == 0x8010dc3cu ? OF_NATIVE_SLOT(83) : \
    (unsigned)(a) == 0x8010e1e4u ? OF_NATIVE_SLOT(84) : \
    (unsigned)(a) == 0x8013b218u ? OF_NATIVE_SLOT(85) : \
    (unsigned)(a) == 0x801590f0u ? OF_NATIVE_SLOT(86) : \
    (unsigned)(a) == 0x80162548u ? OF_NATIVE_SLOT(87) : \
    (unsigned)(a) == 0x801625d0u ? OF_NATIVE_SLOT(88) : \
    (unsigned)(a) == 0x801627f4u ? OF_NATIVE_SLOT(89) : \
    (unsigned)(a) == 0x80162bf8u ? OF_NATIVE_SLOT(90) : \
    (unsigned)(a) == 0x80162c08u ? OF_NATIVE_SLOT(91) : \
    (unsigned)(a) == 0x80168fa4u ? OF_NATIVE_SLOT(92) : \
    (unsigned)(a) == 0x8016d2e8u ? OF_NATIVE_SLOT(93) : \
    (unsigned)(a) == 0x8016d7b8u ? OF_NATIVE_SLOT(94) : \
    (unsigned)(a) == 0x801801f8u ? OF_NATIVE_SLOT(95) : \
    (unsigned)(a) == 0x801802acu ? OF_NATIVE_SLOT(96) : \
    (unsigned)(a) == 0x801803c4u ? OF_NATIVE_SLOT(97) : \
    (unsigned)(a) == 0x8018a16cu ? OF_NATIVE_SLOT(98) : \
    (unsigned)(a) == 0x8018f470u ? OF_NATIVE_SLOT(99) : \
    (unsigned)(a) == 0x80190c44u ? OF_NATIVE_SLOT(100) : \
    (unsigned)(a) == 0x8019a5e4u ? OF_NATIVE_SLOT(101) : \
    (unsigned)(a) == 0x8019a608u ? OF_NATIVE_SLOT(102) : \
    (unsigned)(a) == 0x801b0a5cu ? OF_NATIVE_SLOT(103) : \
    (unsigned)(a) == 0x801c9e14u ? OF_NATIVE_SLOT(104) : \
    (unsigned)(a) == 0x801cf820u ? OF_NATIVE_SLOT(105) : \
    (unsigned)(a) == 0x801cfb88u ? OF_NATIVE_SLOT(106) : \
    (unsigned)(a) == 0x801cfca4u ? OF_NATIVE_SLOT(107) : \
    (unsigned)(a) == 0x801cff74u ? OF_NATIVE_SLOT(108) : \
    (unsigned)(a) == 0x801df45cu ? OF_NATIVE_SLOT(109) : \
    (unsigned)(a) == 0x801e2cc8u ? OF_NATIVE_SLOT(110) : \
    (unsigned)(a) == 0x8022a3f0u ? OF_NATIVE_SLOT(111) : \
    (unsigned)(a) == 0x80233650u ? OF_NATIVE_SLOT(112) : \
    (unsigned)(a) == 0x80233d50u ? OF_NATIVE_SLOT(113) : \
    (unsigned)(a) == 0x80233e80u ? OF_NATIVE_SLOT(114) : \
    (unsigned)(a) == 0x80234368u ? OF_NATIVE_SLOT(115) : \
    (unsigned)(a) == 0x80234a90u ? OF_NATIVE_SLOT(116) : \
    (unsigned)(a) == 0x80234cc4u ? OF_NATIVE_SLOT(117) : \
    (unsigned)(a) == 0x80234ec4u ? OF_NATIVE_SLOT(118) : \
    (unsigned)(a) == 0x80235188u ? OF_NATIVE_SLOT(119) : \
    (unsigned)(a) == 0x80239f8cu ? OF_NATIVE_SLOT(120) : \
    (unsigned)(a) == 0x80241254u ? OF_NATIVE_SLOT(121) : \
    (unsigned)(a) == 0x80241444u ? OF_NATIVE_SLOT(122) : \
    (unsigned)(a) == 0x802416a8u ? OF_NATIVE_SLOT(123) : \
    (unsigned)(a) == 0x80241d2cu ? OF_NATIVE_SLOT(124) : \
    (unsigned)(a) == 0x802466e8u ? OF_NATIVE_SLOT(125) : \
    (unsigned)(a) == 0x80248f7cu ? OF_NATIVE_SLOT(126) : \
    (unsigned)(a) == 0x80249e4cu ? OF_NATIVE_SLOT(127) : \
    (unsigned)(a) == 0x8024a410u ? OF_NATIVE_SLOT(128) : \
    (unsigned)(a) == 0x8024b4a8u ? OF_NATIVE_SLOT(129) : \
    (unsigned)(a) == 0x8025ed4cu ? OF_NATIVE_SLOT(130) : \
    (unsigned)(a) == 0x8025fe1cu ? OF_NATIVE_SLOT(131) : \
    (unsigned)(a) == 0x8025fec8u ? OF_NATIVE_SLOT(132) : \
    (unsigned)(a) == 0x80262cd0u ? OF_NATIVE_SLOT(133) : \
    (unsigned)(a) == 0x80267afcu ? OF_NATIVE_SLOT(134) : \
    (unsigned)(a) == 0x802690a4u ? OF_NATIVE_SLOT(135) : \
    (unsigned)(a) == 0x802690acu ? OF_NATIVE_SLOT(136) : \
    (unsigned)(a) == 0x802690b4u ? OF_NATIVE_SLOT(137) : \
    (unsigned)(a) == 0x802690dcu ? OF_NATIVE_SLOT(138) : \
    (unsigned)(a) == 0x802690e4u ? OF_NATIVE_SLOT(139) : \
    (unsigned)(a) == 0x802690ecu ? OF_NATIVE_SLOT(140) : \
    (unsigned)(a) == 0x802690f4u ? OF_NATIVE_SLOT(141) : \
    (unsigned)(a) == 0x802690fcu ? OF_NATIVE_SLOT(142) : \
    (unsigned)(a) == 0x8026d310u ? OF_NATIVE_SLOT(143) : \
    (unsigned)(a) == 0x8026d358u ? OF_NATIVE_SLOT(144) : \
    (unsigned)(a) == 0x8026d3c8u ? OF_NATIVE_SLOT(145) : \
    (unsigned)(a) == 0x8026d3d8u ? OF_NATIVE_SLOT(146) : \
    (unsigned)(a) == 0x8026d4b4u ? OF_NATIVE_SLOT(147) : \
    (unsigned)(a) == 0x8026e40cu ? OF_NATIVE_SLOT(148) : \
    (unsigned)(a) == 0x802a98fcu ? OF_NATIVE_SLOT(149) : \
    (unsigned)(a) == 0x802ac8d8u ? OF_NATIVE_SLOT(150) : \
    (unsigned)(a) == 0x802acee8u ? OF_NATIVE_SLOT(151) : \
    (unsigned)(a) == 0x802ad070u ? OF_NATIVE_SLOT(152) : \
    (unsigned)(a) == 0x802add18u ? OF_NATIVE_SLOT(153) : \
    (unsigned)(a) == 0x802ade28u ? OF_NATIVE_SLOT(154) : \
    (unsigned)(a) == 0x802adea8u ? OF_NATIVE_SLOT(155) : \
    (unsigned)(a) == 0x802b0980u ? OF_NATIVE_SLOT(156) : \
    (unsigned)(a) == 0x802b0a08u ? OF_NATIVE_SLOT(157) : \
    (unsigned)(a) == 0x802b7658u ? OF_NATIVE_SLOT(158) : \
    (unsigned)(a) == 0x8037c35cu ? OF_NATIVE_SLOT(159) : \
    (unsigned)(a) == 0x803823c8u ? OF_NATIVE_SLOT(160) : \
    (unsigned)(a) == 0x803824a4u ? OF_NATIVE_SLOT(161) : \
    (unsigned)(a) == 0x8039058cu ? OF_NATIVE_SLOT(162) : \
    (unsigned)(a) == 0x8039476cu ? OF_NATIVE_SLOT(163) : \
    (unsigned)(a) == 0x80394dfcu ? OF_NATIVE_SLOT(164) : \
    (unsigned)(a) == 0x80396b44u ? OF_NATIVE_SLOT(165) : \
    (unsigned)(a) == 0x80396d50u ? OF_NATIVE_SLOT(166) : \
    (unsigned)(a) == 0x80397224u ? OF_NATIVE_SLOT(167) : \
    (unsigned)(a) == 0x803973b4u ? OF_NATIVE_SLOT(168) : \
    (unsigned)(a) == 0x8039a3f8u ? OF_NATIVE_SLOT(169) : \
    (unsigned)(a) == 0x8039a6a4u ? OF_NATIVE_SLOT(170) : \
    (unsigned)(a) == 0x8039a970u ? OF_NATIVE_SLOT(171) : \
    (unsigned)(a) == 0x803a447cu ? OF_NATIVE_SLOT(172) : \
    (unsigned)(a) == 0x803a448cu ? OF_NATIVE_SLOT(173) : \
    (unsigned)(a) == 0x803a8a2cu ? OF_NATIVE_SLOT(174) : \
    (unsigned)(a) == 0x803aa3f8u ? OF_NATIVE_SLOT(175) : \
    (unsigned)(a) == 0x803f4e04u ? OF_NATIVE_SLOT(176) : \
    (unsigned)(a) == 0x8043fea4u ? OF_NATIVE_SLOT(177) : \
    (unsigned)(a) == 0x8043fed0u ? OF_NATIVE_SLOT(178) : \
    (unsigned)(a) == 0x804401a8u ? OF_NATIVE_SLOT(179) : \
    (unsigned)(a) == 0x80440220u ? OF_NATIVE_SLOT(180) : \
    (unsigned)(a) == 0x80440230u ? OF_NATIVE_SLOT(181) : \
    (unsigned)(a) == 0x80440238u ? OF_NATIVE_SLOT(182) : \
    (unsigned)(a)) : (unsigned)(a))
#endif
