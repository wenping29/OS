/*
 * idt.c — IDT 初始化
 *
 * 建立 256 个中断门，全部指向 arch/x86_64/interrupt.S 生成的 isr_N 入口。
 * 每个门为 64 位中断门（0x8E），代码段选择子 0x08（GDT 第 1 项）。
 */

#include <hal/x86_64/interrupt.h>

/* 汇编生成的中断入口符号（由 interrupt.S 导出） */
extern void isr_0(void);
extern void isr_1(void);
extern void isr_2(void);
extern void isr_3(void);
extern void isr_4(void);
extern void isr_5(void);
extern void isr_6(void);
extern void isr_7(void);
extern void isr_8(void);
extern void isr_9(void);
extern void isr_10(void);
extern void isr_11(void);
extern void isr_12(void);
extern void isr_13(void);
extern void isr_14(void);
extern void isr_15(void);
extern void isr_16(void);
extern void isr_17(void);
extern void isr_18(void);
extern void isr_19(void);
extern void isr_20(void);
extern void isr_21(void);
extern void isr_22(void);
extern void isr_23(void);
extern void isr_24(void);
extern void isr_25(void);
extern void isr_26(void);
extern void isr_27(void);
extern void isr_28(void);
extern void isr_29(void);
extern void isr_30(void);
extern void isr_31(void);

/* 用宏声明 32..255 的入口 */
#define DECLARE_ISR(n) extern void isr_##n(void);
DECLARE_ISR(32)  DECLARE_ISR(33)  DECLARE_ISR(34)  DECLARE_ISR(35)
DECLARE_ISR(36)  DECLARE_ISR(37)  DECLARE_ISR(38)  DECLARE_ISR(39)
DECLARE_ISR(40)  DECLARE_ISR(41)  DECLARE_ISR(42)  DECLARE_ISR(43)
DECLARE_ISR(44)  DECLARE_ISR(45)  DECLARE_ISR(46)  DECLARE_ISR(47)
DECLARE_ISR(48)  DECLARE_ISR(49)  DECLARE_ISR(50)  DECLARE_ISR(51)
DECLARE_ISR(52)  DECLARE_ISR(53)  DECLARE_ISR(54)  DECLARE_ISR(55)
DECLARE_ISR(56)  DECLARE_ISR(57)  DECLARE_ISR(58)  DECLARE_ISR(59)
DECLARE_ISR(60)  DECLARE_ISR(61)  DECLARE_ISR(62)  DECLARE_ISR(63)
DECLARE_ISR(64)  DECLARE_ISR(65)  DECLARE_ISR(66)  DECLARE_ISR(67)
DECLARE_ISR(68)  DECLARE_ISR(69)  DECLARE_ISR(70)  DECLARE_ISR(71)
DECLARE_ISR(72)  DECLARE_ISR(73)  DECLARE_ISR(74)  DECLARE_ISR(75)
DECLARE_ISR(76)  DECLARE_ISR(77)  DECLARE_ISR(78)  DECLARE_ISR(79)
DECLARE_ISR(80)  DECLARE_ISR(81)  DECLARE_ISR(82)  DECLARE_ISR(83)
DECLARE_ISR(84)  DECLARE_ISR(85)  DECLARE_ISR(86)  DECLARE_ISR(87)
DECLARE_ISR(88)  DECLARE_ISR(89)  DECLARE_ISR(90)  DECLARE_ISR(91)
DECLARE_ISR(92)  DECLARE_ISR(93)  DECLARE_ISR(94)  DECLARE_ISR(95)
DECLARE_ISR(96)  DECLARE_ISR(97)  DECLARE_ISR(98)  DECLARE_ISR(99)
DECLARE_ISR(100) DECLARE_ISR(101) DECLARE_ISR(102) DECLARE_ISR(103)
DECLARE_ISR(104) DECLARE_ISR(105) DECLARE_ISR(106) DECLARE_ISR(107)
DECLARE_ISR(108) DECLARE_ISR(109) DECLARE_ISR(110) DECLARE_ISR(111)
DECLARE_ISR(112) DECLARE_ISR(113) DECLARE_ISR(114) DECLARE_ISR(115)
DECLARE_ISR(116) DECLARE_ISR(117) DECLARE_ISR(118) DECLARE_ISR(119)
DECLARE_ISR(120) DECLARE_ISR(121) DECLARE_ISR(122) DECLARE_ISR(123)
DECLARE_ISR(124) DECLARE_ISR(125) DECLARE_ISR(126) DECLARE_ISR(127)
DECLARE_ISR(128) DECLARE_ISR(129) DECLARE_ISR(130) DECLARE_ISR(131)
DECLARE_ISR(132) DECLARE_ISR(133) DECLARE_ISR(134) DECLARE_ISR(135)
DECLARE_ISR(136) DECLARE_ISR(137) DECLARE_ISR(138) DECLARE_ISR(139)
DECLARE_ISR(140) DECLARE_ISR(141) DECLARE_ISR(142) DECLARE_ISR(143)
DECLARE_ISR(144) DECLARE_ISR(145) DECLARE_ISR(146) DECLARE_ISR(147)
DECLARE_ISR(148) DECLARE_ISR(149) DECLARE_ISR(150) DECLARE_ISR(151)
DECLARE_ISR(152) DECLARE_ISR(153) DECLARE_ISR(154) DECLARE_ISR(155)
DECLARE_ISR(156) DECLARE_ISR(157) DECLARE_ISR(158) DECLARE_ISR(159)
DECLARE_ISR(160) DECLARE_ISR(161) DECLARE_ISR(162) DECLARE_ISR(163)
DECLARE_ISR(164) DECLARE_ISR(165) DECLARE_ISR(166) DECLARE_ISR(167)
DECLARE_ISR(168) DECLARE_ISR(169) DECLARE_ISR(170) DECLARE_ISR(171)
DECLARE_ISR(172) DECLARE_ISR(173) DECLARE_ISR(174) DECLARE_ISR(175)
DECLARE_ISR(176) DECLARE_ISR(177) DECLARE_ISR(178) DECLARE_ISR(179)
DECLARE_ISR(180) DECLARE_ISR(181) DECLARE_ISR(182) DECLARE_ISR(183)
DECLARE_ISR(184) DECLARE_ISR(185) DECLARE_ISR(186) DECLARE_ISR(187)
DECLARE_ISR(188) DECLARE_ISR(189) DECLARE_ISR(190) DECLARE_ISR(191)
DECLARE_ISR(192) DECLARE_ISR(193) DECLARE_ISR(194) DECLARE_ISR(195)
DECLARE_ISR(196) DECLARE_ISR(197) DECLARE_ISR(198) DECLARE_ISR(199)
DECLARE_ISR(200) DECLARE_ISR(201) DECLARE_ISR(202) DECLARE_ISR(203)
DECLARE_ISR(204) DECLARE_ISR(205) DECLARE_ISR(206) DECLARE_ISR(207)
DECLARE_ISR(208) DECLARE_ISR(209) DECLARE_ISR(210) DECLARE_ISR(211)
DECLARE_ISR(212) DECLARE_ISR(213) DECLARE_ISR(214) DECLARE_ISR(215)
DECLARE_ISR(216) DECLARE_ISR(217) DECLARE_ISR(218) DECLARE_ISR(219)
DECLARE_ISR(220) DECLARE_ISR(221) DECLARE_ISR(222) DECLARE_ISR(223)
DECLARE_ISR(224) DECLARE_ISR(225) DECLARE_ISR(226) DECLARE_ISR(227)
DECLARE_ISR(228) DECLARE_ISR(229) DECLARE_ISR(230) DECLARE_ISR(231)
DECLARE_ISR(232) DECLARE_ISR(233) DECLARE_ISR(234) DECLARE_ISR(235)
DECLARE_ISR(236) DECLARE_ISR(237) DECLARE_ISR(238) DECLARE_ISR(239)
DECLARE_ISR(240) DECLARE_ISR(241) DECLARE_ISR(242) DECLARE_ISR(243)
DECLARE_ISR(244) DECLARE_ISR(245) DECLARE_ISR(246) DECLARE_ISR(247)
DECLARE_ISR(248) DECLARE_ISR(249) DECLARE_ISR(250) DECLARE_ISR(251)
DECLARE_ISR(252) DECLARE_ISR(253) DECLARE_ISR(254) DECLARE_ISR(255)

/* 入口地址表：下标 = 向量号 */
static void *isr_table[IDT_ENTRIES] = {
    isr_0,   isr_1,   isr_2,   isr_3,   isr_4,   isr_5,   isr_6,   isr_7,
    isr_8,   isr_9,   isr_10,  isr_11,  isr_12,  isr_13,  isr_14,  isr_15,
    isr_16,  isr_17,  isr_18,  isr_19,  isr_20,  isr_21,  isr_22,  isr_23,
    isr_24,  isr_25,  isr_26,  isr_27,  isr_28,  isr_29,  isr_30,  isr_31,
    isr_32,  isr_33,  isr_34,  isr_35,  isr_36,  isr_37,  isr_38,  isr_39,
    isr_40,  isr_41,  isr_42,  isr_43,  isr_44,  isr_45,  isr_46,  isr_47,
    isr_48,  isr_49,  isr_50,  isr_51,  isr_52,  isr_53,  isr_54,  isr_55,
    isr_56,  isr_57,  isr_58,  isr_59,  isr_60,  isr_61,  isr_62,  isr_63,
    isr_64,  isr_65,  isr_66,  isr_67,  isr_68,  isr_69,  isr_70,  isr_71,
    isr_72,  isr_73,  isr_74,  isr_75,  isr_76,  isr_77,  isr_78,  isr_79,
    isr_80,  isr_81,  isr_82,  isr_83,  isr_84,  isr_85,  isr_86,  isr_87,
    isr_88,  isr_89,  isr_90,  isr_91,  isr_92,  isr_93,  isr_94,  isr_95,
    isr_96,  isr_97,  isr_98,  isr_99,  isr_100, isr_101, isr_102, isr_103,
    isr_104, isr_105, isr_106, isr_107, isr_108, isr_109, isr_110, isr_111,
    isr_112, isr_113, isr_114, isr_115, isr_116, isr_117, isr_118, isr_119,
    isr_120, isr_121, isr_122, isr_123, isr_124, isr_125, isr_126, isr_127,
    isr_128, isr_129, isr_130, isr_131, isr_132, isr_133, isr_134, isr_135,
    isr_136, isr_137, isr_138, isr_139, isr_140, isr_141, isr_142, isr_143,
    isr_144, isr_145, isr_146, isr_147, isr_148, isr_149, isr_150, isr_151,
    isr_152, isr_153, isr_154, isr_155, isr_156, isr_157, isr_158, isr_159,
    isr_160, isr_161, isr_162, isr_163, isr_164, isr_165, isr_166, isr_167,
    isr_168, isr_169, isr_170, isr_171, isr_172, isr_173, isr_174, isr_175,
    isr_176, isr_177, isr_178, isr_179, isr_180, isr_181, isr_182, isr_183,
    isr_184, isr_185, isr_186, isr_187, isr_188, isr_189, isr_190, isr_191,
    isr_192, isr_193, isr_194, isr_195, isr_196, isr_197, isr_198, isr_199,
    isr_200, isr_201, isr_202, isr_203, isr_204, isr_205, isr_206, isr_207,
    isr_208, isr_209, isr_210, isr_211, isr_212, isr_213, isr_214, isr_215,
    isr_216, isr_217, isr_218, isr_219, isr_220, isr_221, isr_222, isr_223,
    isr_224, isr_225, isr_226, isr_227, isr_228, isr_229, isr_230, isr_231,
    isr_232, isr_233, isr_234, isr_235, isr_236, isr_237, isr_238, isr_239,
    isr_240, isr_241, isr_242, isr_243, isr_244, isr_245, isr_246, isr_247,
    isr_248, isr_249, isr_250, isr_251, isr_252, isr_253, isr_254, isr_255,
};

static idt_gate_t idt[IDT_ENTRIES];
static idtr_t idtr;

void idt_init(void)
{
    for (int i = 0; i < IDT_ENTRIES; i++) {
        uint64_t addr = (uint64_t)isr_table[i];
        idt[i].offset_low  = (uint16_t)(addr & 0xFFFF);
        idt[i].selector    = 0x08;       /* GDT 代码段 */
        idt[i].ist         = 0;
        idt[i].type_attr   = 0x8E;       /* present | 64-bit interrupt gate */
        idt[i].offset_mid  = (uint16_t)((addr >> 16) & 0xFFFF);
        idt[i].offset_high = (uint32_t)(addr >> 32);
        idt[i].reserved    = 0;
    }

    idtr.limit = sizeof(idt) - 1;
    idtr.base  = (uint64_t)&idt;

    __asm__ volatile("lidt %0" : : "m"(idtr));
}
