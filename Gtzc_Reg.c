/**
 * \author Mr.Nobody
 * \file Gtzc_Reg.c
 * \ingroup Gtzc
 * \brief Gtzc module Reg component source file
 *
 * This component contains the functionality for register operations of the
 * GTZC controller: every accessor takes the register array identification,
 * the instance and the index inside the array, the address is built from the
 * base address of the block (TZSC, TZIC, MPCBB of an SRAM) and the byte offset
 * of the register inside the CMSIS structure of the block. The watermark
 * subregion registers are located by the offsets of the region table.
 *
 * STM32H503 has the privilege controller only (no TZIC, no security
 * configuration registers, no control and lock registers of the TZSC and of
 * the MPCBB): the registers which do not exist there are not listed and the
 * illegal access source list is empty.
 *
 */

/* ============================= INCLUDES =================================== */
#include "Gtzc_Reg.h"                       /* Module Reg component header    */
#include "stddef.h"                         /* offsetof() definition          */
/* ========================== PRIVATE DECLARATIONS =========================== */

/** \brief Register value without any bit set */
#define GTZC_REG_BITS_CLEAR            ( 0u )

/** \brief Number of the registers of the SECCFGR / PRIVCFGR arrays of an MPCBB (one per super-block) */
#define GTZC_MPCBB_ARRAY_CNT       ( 32u )

/** \brief Byte offset of a register inside the TZSC structure */
#define GTZC_TZSC_OFFSET( reg )        ( offsetof( GTZC_TZSC_TypeDef, reg ) )

/** \brief Byte offset of a register inside the TZIC structure */
#define GTZC_TZIC_OFFSET( reg )        ( offsetof( GTZC_TZIC_TypeDef, reg ) )

/** \brief Byte offset of a register inside the MPCBB structure */
#define GTZC_MPCBB_OFFSET( reg )       ( offsetof( GTZC_MPCBB_TypeDef, reg ) )

/** \brief Number of the TZSC registers of the SECCFGR / PRIVCFGR arrays (groups 1 to 3) */
#define GTZC_TZSC_ARRAY_CNT        ( GTZC_REG_GROUP_4 )

/* ============================== TYPEDEFS ================================== */

/** \brief Block of the controller a register array belongs to */
typedef enum
{
    GTZC_BLOCK_TZSC    = 0u, /**< TZSC registers (base address of the TZSC)                       */
    GTZC_BLOCK_MPCBB       , /**< MPCBB registers (base address of the MPCBB of the instance)     */
    GTZC_BLOCK_WM_CFG      , /**< Watermark subregion configuration register (region offset table) */
    GTZC_BLOCK_WM_R        , /**< Watermark subregion address register (region offset table)       */
#if defined(GTZC_TZIC1)
    GTZC_BLOCK_TZIC        , /**< TZIC registers (base address of the TZIC)                       */
#endif
    GTZC_BLOCK_CNT           /**< Count of the blocks                                             */
}   gtzc_RegBlock_t;


/** \brief Description of a register array */
typedef struct
{
    gtzc_RegBlock_t Block;   /**< Block of the controller                                  */
    uint32_t        Offset;  /**< Byte offset of the first register of the array in the block */
    gtzc_RegInst_t  InstCnt; /**< Number of the instances                                  */
    gtzc_RegIdx_t   IdxCnt;  /**< Number of the registers in an instance                   */
}   gtzc_RegDesc_t;


/** \brief Byte offsets of the two registers of a watermark subregion inside the TZSC */
typedef struct
{
    uint32_t CfgOffset; /**< Offset of the configuration register (GTZC_TZSC_MPCWMxyCFGR) */
    uint32_t ROffset;   /**< Offset of the address register (GTZC_TZSC_MPCWMxyR)           */
}   gtzc_RegionOffset_t;


/** \brief Position of the bit of a peripheral or of a source inside the register groups */
typedef struct
{
    gtzc_RegGroup_t Group;  /**< Register group (the register of the array)    */
    uint32_t        BitPos; /**< Bit position inside the register              */
}   gtzc_BitPos_t;

/* =========================== LOCAL VARIABLES ============================== */

/** \brief Byte offsets of the watermark subregion registers, indexed by gtzc_Region_t */
static const gtzc_RegionOffset_t gtzc_RegionOffset[ GTZC_REGION_CNT ] =
{
#if defined(OCTOSPI1)
    { GTZC_TZSC_OFFSET( MPCWM1ACFGR ), GTZC_TZSC_OFFSET( MPCWM1AR ) }, /**< GTZC_REGION_OCTOSPI1_A */
    { GTZC_TZSC_OFFSET( MPCWM1BCFGR ), GTZC_TZSC_OFFSET( MPCWM1BR ) }, /**< GTZC_REGION_OCTOSPI1_B */
#endif
#if defined(FMC_Bank1_R)
    { GTZC_TZSC_OFFSET( MPCWM2ACFGR ), GTZC_TZSC_OFFSET( MPCWM2AR ) }, /**< GTZC_REGION_FMC_NOR_A  */
    { GTZC_TZSC_OFFSET( MPCWM2BCFGR ), GTZC_TZSC_OFFSET( MPCWM2BR ) }, /**< GTZC_REGION_FMC_NOR_B  */
#endif
#if defined(FMC_Bank3_R)
    { GTZC_TZSC_OFFSET( MPCWM3ACFGR ), GTZC_TZSC_OFFSET( MPCWM3AR ) }, /**< GTZC_REGION_FMC_NAND   */
#endif
#if defined(FMC_Bank5_6_R)
    { GTZC_TZSC_OFFSET( MPCWM3BCFGR ), GTZC_TZSC_OFFSET( MPCWM3BR ) }, /**< GTZC_REGION_FMC_SDRAM_1 */
#endif
    { GTZC_TZSC_OFFSET( MPCWM4ACFGR ), GTZC_TZSC_OFFSET( MPCWM4AR ) }, /**< GTZC_REGION_BKPSRAM    */
#if defined(FMC_Bank5_6_R)
    { GTZC_TZSC_OFFSET( MPCWM4BCFGR ), GTZC_TZSC_OFFSET( MPCWM4BR ) }, /**< GTZC_REGION_FMC_SDRAM_2 */
#endif
#if defined(OCTOSPI2)
    { GTZC_TZSC_OFFSET( MPCWM5ACFGR ), GTZC_TZSC_OFFSET( MPCWM5AR ) }, /**< GTZC_REGION_OCTOSPI2_A */
    { GTZC_TZSC_OFFSET( MPCWM5BCFGR ), GTZC_TZSC_OFFSET( MPCWM5BR ) }, /**< GTZC_REGION_OCTOSPI2_B */
#endif
};

_Static_assert( ( sizeof( gtzc_RegionOffset ) / sizeof( gtzc_RegionOffset_t ) ) == GTZC_REGION_CNT,
                 "Gtzc_Reg: gtzc_RegionOffset has incorrect size." );


/** \brief Base address of the MPCBB of every SRAM, indexed by gtzc_Sram_t */
static GTZC_MPCBB_TypeDef * const gtzc_MpcbbBase[ GTZC_SRAM_CNT ] =
{
#if defined(GTZC_MPCBB1)
    GTZC_MPCBB1, /**< GTZC_SRAM_1 */
#endif
#if defined(GTZC_MPCBB2)
    GTZC_MPCBB2, /**< GTZC_SRAM_2 */
#endif
#if defined(GTZC_MPCBB3)
    GTZC_MPCBB3, /**< GTZC_SRAM_3 */
#endif
#if defined(GTZC_MPCBB4)
    GTZC_MPCBB4, /**< GTZC_SRAM_4 */
#endif
#if defined(GTZC_MPCBB5)
    GTZC_MPCBB5, /**< GTZC_SRAM_5 */
#endif
};

_Static_assert( ( sizeof( gtzc_MpcbbBase ) / sizeof( GTZC_MPCBB_TypeDef * ) ) == GTZC_SRAM_CNT,
                 "Gtzc_Reg: gtzc_MpcbbBase has incorrect size." );


/** \brief Description of the register arrays, indexed by gtzc_RegId_t */
static const gtzc_RegDesc_t gtzc_RegDesc[ GTZC_REG_CNT ] =
{
    { GTZC_BLOCK_TZSC  , GTZC_TZSC_OFFSET( PRIVCFGR1 ) , 1u              , GTZC_TZSC_ARRAY_CNT  }, /**< TZSC_PRIVCFGR */
    { GTZC_BLOCK_WM_CFG, 0u                            , GTZC_REGION_CNT , 1u                   }, /**< MPCWM_CFGR */
    { GTZC_BLOCK_WM_R  , 0u                            , GTZC_REGION_CNT , 1u                   }, /**< MPCWM_R */
    { GTZC_BLOCK_MPCBB , GTZC_MPCBB_OFFSET( PRIVCFGR ), GTZC_SRAM_CNT   , GTZC_MPCBB_ARRAY_CNT }, /**< MPCBB_PRIV   */
#if defined(GTZC_TZIC1)
    { GTZC_BLOCK_TZSC  , GTZC_TZSC_OFFSET( CR )        , 1u              , 1u                   }, /**< TZSC_CR */
    { GTZC_BLOCK_TZSC  , GTZC_TZSC_OFFSET( SECCFGR1 )  , 1u              , GTZC_TZSC_ARRAY_CNT  }, /**< TZSC_SECCFGR */
    { GTZC_BLOCK_TZIC  , GTZC_TZIC_OFFSET( IER1 )      , 1u              , GTZC_REG_GROUP_CNT   }, /**< TZIC_IER */
    { GTZC_BLOCK_TZIC  , GTZC_TZIC_OFFSET( SR1 )       , 1u              , GTZC_REG_GROUP_CNT   }, /**< TZIC_SR */
    { GTZC_BLOCK_TZIC  , GTZC_TZIC_OFFSET( FCR1 )      , 1u              , GTZC_REG_GROUP_CNT   }, /**< TZIC_FCR */
    { GTZC_BLOCK_MPCBB , GTZC_MPCBB_OFFSET( CR )       , GTZC_SRAM_CNT   , 1u                   }, /**< MPCBB_CR */
    { GTZC_BLOCK_MPCBB , GTZC_MPCBB_OFFSET( CFGLOCKR1 ), GTZC_SRAM_CNT   , 1u                   }, /**< MPCBB_CFGLOCK */
    { GTZC_BLOCK_MPCBB , GTZC_MPCBB_OFFSET( SECCFGR )  , GTZC_SRAM_CNT   , GTZC_MPCBB_ARRAY_CNT }, /**< MPCBB_SEC    */
#endif
};

_Static_assert( ( sizeof( gtzc_RegDesc ) / sizeof( gtzc_RegDesc_t ) ) == GTZC_REG_CNT,
                 "Gtzc_Reg: gtzc_RegDesc has incorrect size." );

/** \brief Distance of the last register of an array of consecutive registers (PRIVCFGR3, IER4) from the first one */
#define GTZC_REG_TZSC_ARRAY_SPAN           ( 2u * sizeof( uint32_t ) )
#define GTZC_REG_TZIC_ARRAY_SPAN           ( 3u * sizeof( uint32_t ) )

/* The arrays of consecutive registers are addressed by the index: the registers must follow each other */
_Static_assert( GTZC_TZSC_OFFSET( PRIVCFGR3 ) == ( GTZC_TZSC_OFFSET( PRIVCFGR1 ) + GTZC_REG_TZSC_ARRAY_SPAN ),
                 "Gtzc_Reg: PRIVCFGR1 to PRIVCFGR3 are not consecutive." );
_Static_assert( ( sizeof( ( (GTZC_MPCBB_TypeDef *)GTZC_NULL_PTR )->PRIVCFGR ) / sizeof( uint32_t ) ) ==
                  GTZC_MPCBB_ARRAY_CNT,
                 "Gtzc_Reg: PRIVCFGR array of the MPCBB has an unexpected size." );
#if defined(GTZC_TZIC1)
_Static_assert( GTZC_TZSC_OFFSET( SECCFGR3 ) == ( GTZC_TZSC_OFFSET( SECCFGR1 ) + GTZC_REG_TZSC_ARRAY_SPAN ),
                 "Gtzc_Reg: SECCFGR1 to SECCFGR3 are not consecutive." );
_Static_assert( GTZC_TZIC_OFFSET( IER4 ) == ( GTZC_TZIC_OFFSET( IER1 ) + GTZC_REG_TZIC_ARRAY_SPAN ),
                 "Gtzc_Reg: IER1 to IER4 are not consecutive." );
_Static_assert( GTZC_TZIC_OFFSET( SR4 ) == ( GTZC_TZIC_OFFSET( SR1 ) + GTZC_REG_TZIC_ARRAY_SPAN ),
                 "Gtzc_Reg: SR1 to SR4 are not consecutive." );
_Static_assert( GTZC_TZIC_OFFSET( FCR4 ) == ( GTZC_TZIC_OFFSET( FCR1 ) + GTZC_REG_TZIC_ARRAY_SPAN ),
                 "Gtzc_Reg: FCR1 to FCR4 are not consecutive." );
#endif


/** \brief Bit position of every peripheral, indexed by gtzc_Periph_t */
static const gtzc_BitPos_t gtzc_PeriphBitPos[ GTZC_PERIPH_CNT ] =
{
#if defined(GTZC_CFGR1_TIM2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM2_Pos }, /**< GTZC_PERIPH_TIM2 */
#endif
#if defined(GTZC_CFGR1_TIM3_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM3_Pos }, /**< GTZC_PERIPH_TIM3 */
#endif
#if defined(GTZC_CFGR1_TIM4_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM4_Pos }, /**< GTZC_PERIPH_TIM4 */
#endif
#if defined(GTZC_CFGR1_TIM5_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM5_Pos }, /**< GTZC_PERIPH_TIM5 */
#endif
#if defined(GTZC_CFGR1_TIM6_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM6_Pos }, /**< GTZC_PERIPH_TIM6 */
#endif
#if defined(GTZC_CFGR1_TIM7_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM7_Pos }, /**< GTZC_PERIPH_TIM7 */
#endif
#if defined(GTZC_CFGR1_TIM12_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM12_Pos }, /**< GTZC_PERIPH_TIM12 */
#endif
#if defined(GTZC_CFGR1_TIM13_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM13_Pos }, /**< GTZC_PERIPH_TIM13 */
#endif
#if defined(GTZC_CFGR1_TIM14_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM14_Pos }, /**< GTZC_PERIPH_TIM14 */
#endif
#if defined(GTZC_CFGR1_WWDG_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_WWDG_Pos }, /**< GTZC_PERIPH_WWDG */
#endif
#if defined(GTZC_CFGR1_IWDG_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_IWDG_Pos }, /**< GTZC_PERIPH_IWDG */
#endif
#if defined(GTZC_CFGR1_SPI2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_SPI2_Pos }, /**< GTZC_PERIPH_SPI2 */
#endif
#if defined(GTZC_CFGR1_SPI3_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_SPI3_Pos }, /**< GTZC_PERIPH_SPI3 */
#endif
#if defined(GTZC_CFGR1_USART2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART2_Pos }, /**< GTZC_PERIPH_USART2 */
#endif
#if defined(GTZC_CFGR1_USART3_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART3_Pos }, /**< GTZC_PERIPH_USART3 */
#endif
#if defined(GTZC_CFGR1_UART4_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART4_Pos }, /**< GTZC_PERIPH_UART4 */
#endif
#if defined(GTZC_CFGR1_UART5_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART5_Pos }, /**< GTZC_PERIPH_UART5 */
#endif
#if defined(GTZC_CFGR1_I2C1_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_I2C1_Pos }, /**< GTZC_PERIPH_I2C1 */
#endif
#if defined(GTZC_CFGR1_I2C2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_I2C2_Pos }, /**< GTZC_PERIPH_I2C2 */
#endif
#if defined(GTZC_CFGR1_I3C1_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_I3C1_Pos }, /**< GTZC_PERIPH_I3C1 */
#endif
#if defined(GTZC_CFGR1_CRS_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_CRS_Pos }, /**< GTZC_PERIPH_CRS */
#endif
#if defined(GTZC_CFGR1_USART6_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART6_Pos }, /**< GTZC_PERIPH_USART6 */
#endif
#if defined(GTZC_CFGR1_USART10_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART10_Pos }, /**< GTZC_PERIPH_USART10 */
#endif
#if defined(GTZC_CFGR1_USART11_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART11_Pos }, /**< GTZC_PERIPH_USART11 */
#endif
#if defined(GTZC_CFGR1_HDMICEC_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_HDMICEC_Pos }, /**< GTZC_PERIPH_HDMICEC */
#endif
#if defined(GTZC_CFGR1_DAC1_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_DAC1_Pos }, /**< GTZC_PERIPH_DAC1 */
#endif
#if defined(GTZC_CFGR1_UART7_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART7_Pos }, /**< GTZC_PERIPH_UART7 */
#endif
#if defined(GTZC_CFGR1_UART8_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART8_Pos }, /**< GTZC_PERIPH_UART8 */
#endif
#if defined(GTZC_CFGR1_UART9_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART9_Pos }, /**< GTZC_PERIPH_UART9 */
#endif
#if defined(GTZC_CFGR1_UART12_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART12_Pos }, /**< GTZC_PERIPH_UART12 */
#endif
#if defined(GTZC_CFGR1_DTS_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_DTS_Pos }, /**< GTZC_PERIPH_DTS */
#endif
#if defined(GTZC_CFGR1_LPTIM2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_LPTIM2_Pos }, /**< GTZC_PERIPH_LPTIM2 */
#endif
#if defined(GTZC_CFGR2_FDCAN1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_FDCAN1_Pos }, /**< GTZC_PERIPH_FDCAN1 */
#endif
#if defined(GTZC_CFGR2_FDCAN2_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_FDCAN2_Pos }, /**< GTZC_PERIPH_FDCAN2 */
#endif
#if defined(GTZC_CFGR2_UCPD1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_UCPD1_Pos }, /**< GTZC_PERIPH_UCPD1 */
#endif
#if defined(GTZC_CFGR2_OPAMP_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_OPAMP_Pos }, /**< GTZC_PERIPH_OPAMP */
#endif
#if defined(GTZC_CFGR2_COMP_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_COMP_Pos }, /**< GTZC_PERIPH_COMP */
#endif
#if defined(GTZC_CFGR2_FDCAN3_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_FDCAN3_Pos }, /**< GTZC_PERIPH_FDCAN3 */
#endif
#if defined(GTZC_CFGR2_TIM1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM1_Pos }, /**< GTZC_PERIPH_TIM1 */
#endif
#if defined(GTZC_CFGR2_SPI1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SPI1_Pos }, /**< GTZC_PERIPH_SPI1 */
#endif
#if defined(GTZC_CFGR2_TIM8_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM8_Pos }, /**< GTZC_PERIPH_TIM8 */
#endif
#if defined(GTZC_CFGR2_USART1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_USART1_Pos }, /**< GTZC_PERIPH_USART1 */
#endif
#if defined(GTZC_CFGR2_TIM15_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM15_Pos }, /**< GTZC_PERIPH_TIM15 */
#endif
#if defined(GTZC_CFGR2_TIM16_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM16_Pos }, /**< GTZC_PERIPH_TIM16 */
#endif
#if defined(GTZC_CFGR2_TIM17_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM17_Pos }, /**< GTZC_PERIPH_TIM17 */
#endif
#if defined(GTZC_CFGR2_SPI4_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SPI4_Pos }, /**< GTZC_PERIPH_SPI4 */
#endif
#if defined(GTZC_CFGR2_SPI6_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SPI6_Pos }, /**< GTZC_PERIPH_SPI6 */
#endif
#if defined(GTZC_CFGR2_SAI1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SAI1_Pos }, /**< GTZC_PERIPH_SAI1 */
#endif
#if defined(GTZC_CFGR2_SAI2_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SAI2_Pos }, /**< GTZC_PERIPH_SAI2 */
#endif
#if defined(GTZC_CFGR2_USB_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_USB_Pos }, /**< GTZC_PERIPH_USB */
#endif
#if defined(GTZC_CFGR2_LTDC_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LTDC_Pos }, /**< GTZC_PERIPH_LTDC */
#endif
#if defined(GTZC_CFGR2_GFXTIM_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_GFXTIM_Pos }, /**< GTZC_PERIPH_GFXTIM */
#endif
#if defined(GTZC_CFGR2_SPI5_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SPI5_Pos }, /**< GTZC_PERIPH_SPI5 */
#endif
#if defined(GTZC_CFGR2_LPUART1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPUART1_Pos }, /**< GTZC_PERIPH_LPUART1 */
#endif
#if defined(GTZC_CFGR2_I2C3_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_I2C3_Pos }, /**< GTZC_PERIPH_I2C3 */
#endif
#if defined(GTZC_CFGR2_I2C4_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_I2C4_Pos }, /**< GTZC_PERIPH_I2C4 */
#endif
#if defined(GTZC_CFGR2_LPTIM1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPTIM1_Pos }, /**< GTZC_PERIPH_LPTIM1 */
#endif
#if defined(GTZC_CFGR2_LPTIM3_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPTIM3_Pos }, /**< GTZC_PERIPH_LPTIM3 */
#endif
#if defined(GTZC_CFGR2_LPTIM4_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPTIM4_Pos }, /**< GTZC_PERIPH_LPTIM4 */
#endif
#if defined(GTZC_CFGR2_LPTIM5_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPTIM5_Pos }, /**< GTZC_PERIPH_LPTIM5 */
#endif
#if defined(GTZC_CFGR3_LPTIM6_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_LPTIM6_Pos }, /**< GTZC_PERIPH_LPTIM6 */
#endif
#if defined(GTZC_CFGR3_VREFBUF_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_VREFBUF_Pos }, /**< GTZC_PERIPH_VREFBUF */
#endif
#if defined(GTZC_CFGR3_I3C2_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_I3C2_Pos }, /**< GTZC_PERIPH_I3C2 */
#endif
#if defined(GTZC_CFGR3_CCB_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_CCB_Pos }, /**< GTZC_PERIPH_CCB */
#endif
#if defined(GTZC_CFGR3_OCTOSPIM_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OCTOSPIM_Pos }, /**< GTZC_PERIPH_OCTOSPIM */
#endif
#if defined(GTZC_CFGR3_ADC3_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ADC3_Pos }, /**< GTZC_PERIPH_ADC3 */
#endif
#if defined(GTZC_CFGR3_ADF1_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ADF1_Pos }, /**< GTZC_PERIPH_ADF1 */
#endif
#if defined(GTZC_CFGR3_CRC_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_CRC_Pos }, /**< GTZC_PERIPH_CRC */
#endif
#if defined(GTZC_CFGR3_CORDIC_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_CORDIC_Pos }, /**< GTZC_PERIPH_CORDIC */
#endif
#if defined(GTZC_CFGR3_FMAC_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_FMAC_Pos }, /**< GTZC_PERIPH_FMAC */
#endif
#if defined(GTZC_CFGR3_ETHERNET_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ETHERNET_Pos }, /**< GTZC_PERIPH_ETHERNET */
#endif
#if defined(GTZC_CFGR3_ICACHE_REG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ICACHE_REG_Pos }, /**< GTZC_PERIPH_ICACHE_REG */
#endif
#if defined(GTZC_CFGR3_DCACHE1_REG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_DCACHE1_REG_Pos }, /**< GTZC_PERIPH_DCACHE1_REG */
#endif
#if defined(GTZC_CFGR3_ADC_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ADC_Pos }, /**< GTZC_PERIPH_ADC */
#endif
#if defined(GTZC_CFGR3_DCMI_PSSI_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_DCMI_PSSI_Pos }, /**< GTZC_PERIPH_DCMI_PSSI */
#endif
#if defined(GTZC_CFGR3_AES_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_AES_Pos }, /**< GTZC_PERIPH_AES */
#endif
#if defined(GTZC_CFGR3_HASH_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_HASH_Pos }, /**< GTZC_PERIPH_HASH */
#endif
#if defined(GTZC_CFGR3_RNG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_RNG_Pos }, /**< GTZC_PERIPH_RNG */
#endif
#if defined(GTZC_CFGR3_SAES_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_SAES_Pos }, /**< GTZC_PERIPH_SAES */
#endif
#if defined(GTZC_CFGR3_PKA_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_PKA_Pos }, /**< GTZC_PERIPH_PKA */
#endif
#if defined(GTZC_CFGR3_SDMMC1_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_SDMMC1_Pos }, /**< GTZC_PERIPH_SDMMC1 */
#endif
#if defined(GTZC_CFGR3_SDMMC2_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_SDMMC2_Pos }, /**< GTZC_PERIPH_SDMMC2 */
#endif
#if defined(GTZC_CFGR3_FMC_REG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_FMC_REG_Pos }, /**< GTZC_PERIPH_FMC_REG */
#endif
#if defined(GTZC_CFGR3_OCTOSPI1_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OCTOSPI1_Pos }, /**< GTZC_PERIPH_OCTOSPI1 */
#endif
#if defined(GTZC_CFGR3_OCTOSPI2_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OCTOSPI2_Pos }, /**< GTZC_PERIPH_OCTOSPI2 */
#endif
#if defined(GTZC_CFGR3_RAMCFG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_RAMCFG_Pos }, /**< GTZC_PERIPH_RAMCFG */
#endif
#if defined(GTZC_CFGR3_MDF1_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_MDF1_Pos }, /**< GTZC_PERIPH_MDF1 */
#endif
#if defined(GTZC_CFGR3_DMA2D_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_DMA2D_Pos }, /**< GTZC_PERIPH_DMA2D */
#endif
#if defined(GTZC_CFGR3_JPEG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_JPEG_Pos }, /**< GTZC_PERIPH_JPEG */
#endif
#if defined(GTZC_CFGR3_OTGHS_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OTGHS_Pos }, /**< GTZC_PERIPH_OTGHS */
#endif
#if defined(GTZC_CFGR3_OTGFS_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OTGFS_Pos }, /**< GTZC_PERIPH_OTGFS */
#endif
};

_Static_assert( ( sizeof( gtzc_PeriphBitPos ) / sizeof( gtzc_BitPos_t ) ) == GTZC_PERIPH_CNT,
                 "Gtzc_Reg: gtzc_PeriphBitPos has incorrect size." );


#if defined(GTZC_TZIC1)
/** \brief Bit position of every illegal access source, indexed by gtzc_IllegalSource_t */
static const gtzc_BitPos_t gtzc_SourceBitPos[ GTZC_SOURCE_CNT ] =
{
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM2_Pos }, /**< GTZC_SOURCE_TIM2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM3_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM3_Pos }, /**< GTZC_SOURCE_TIM3 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM4_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM4_Pos }, /**< GTZC_SOURCE_TIM4 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM5_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM5_Pos }, /**< GTZC_SOURCE_TIM5 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM6_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM6_Pos }, /**< GTZC_SOURCE_TIM6 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM7_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM7_Pos }, /**< GTZC_SOURCE_TIM7 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM12_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM12_Pos }, /**< GTZC_SOURCE_TIM12 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM13_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM13_Pos }, /**< GTZC_SOURCE_TIM13 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM14_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_TIM14_Pos }, /**< GTZC_SOURCE_TIM14 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_WWDG_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_WWDG_Pos }, /**< GTZC_SOURCE_WWDG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_IWDG_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_IWDG_Pos }, /**< GTZC_SOURCE_IWDG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_SPI2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_SPI2_Pos }, /**< GTZC_SOURCE_SPI2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_SPI3_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_SPI3_Pos }, /**< GTZC_SOURCE_SPI3 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART2_Pos }, /**< GTZC_SOURCE_USART2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART3_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART3_Pos }, /**< GTZC_SOURCE_USART3 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART4_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART4_Pos }, /**< GTZC_SOURCE_UART4 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART5_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART5_Pos }, /**< GTZC_SOURCE_UART5 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_I2C1_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_I2C1_Pos }, /**< GTZC_SOURCE_I2C1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_I2C2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_I2C2_Pos }, /**< GTZC_SOURCE_I2C2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_I3C1_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_I3C1_Pos }, /**< GTZC_SOURCE_I3C1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_CRS_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_CRS_Pos }, /**< GTZC_SOURCE_CRS */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART6_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART6_Pos }, /**< GTZC_SOURCE_USART6 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART10_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART10_Pos }, /**< GTZC_SOURCE_USART10 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART11_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_USART11_Pos }, /**< GTZC_SOURCE_USART11 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_HDMICEC_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_HDMICEC_Pos }, /**< GTZC_SOURCE_HDMICEC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_DAC1_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_DAC1_Pos }, /**< GTZC_SOURCE_DAC1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART7_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART7_Pos }, /**< GTZC_SOURCE_UART7 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART8_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART8_Pos }, /**< GTZC_SOURCE_UART8 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART9_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART9_Pos }, /**< GTZC_SOURCE_UART9 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART12_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_UART12_Pos }, /**< GTZC_SOURCE_UART12 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_DTS_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_DTS_Pos }, /**< GTZC_SOURCE_DTS */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_LPTIM2_Pos)
    { GTZC_REG_GROUP_1, GTZC_CFGR1_LPTIM2_Pos }, /**< GTZC_SOURCE_LPTIM2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_FDCAN1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_FDCAN1_Pos }, /**< GTZC_SOURCE_FDCAN1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_FDCAN2_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_FDCAN2_Pos }, /**< GTZC_SOURCE_FDCAN2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_UCPD1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_UCPD1_Pos }, /**< GTZC_SOURCE_UCPD1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_OPAMP_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_OPAMP_Pos }, /**< GTZC_SOURCE_OPAMP */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_COMP_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_COMP_Pos }, /**< GTZC_SOURCE_COMP */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_FDCAN3_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_FDCAN3_Pos }, /**< GTZC_SOURCE_FDCAN3 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM1_Pos }, /**< GTZC_SOURCE_TIM1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SPI1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SPI1_Pos }, /**< GTZC_SOURCE_SPI1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM8_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM8_Pos }, /**< GTZC_SOURCE_TIM8 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_USART1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_USART1_Pos }, /**< GTZC_SOURCE_USART1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM15_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM15_Pos }, /**< GTZC_SOURCE_TIM15 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM16_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM16_Pos }, /**< GTZC_SOURCE_TIM16 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM17_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_TIM17_Pos }, /**< GTZC_SOURCE_TIM17 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SPI4_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SPI4_Pos }, /**< GTZC_SOURCE_SPI4 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SPI6_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SPI6_Pos }, /**< GTZC_SOURCE_SPI6 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SAI1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SAI1_Pos }, /**< GTZC_SOURCE_SAI1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SAI2_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SAI2_Pos }, /**< GTZC_SOURCE_SAI2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_USB_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_USB_Pos }, /**< GTZC_SOURCE_USB */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LTDC_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LTDC_Pos }, /**< GTZC_SOURCE_LTDC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_GFXTIM_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_GFXTIM_Pos }, /**< GTZC_SOURCE_GFXTIM */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SPI5_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_SPI5_Pos }, /**< GTZC_SOURCE_SPI5 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPUART1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPUART1_Pos }, /**< GTZC_SOURCE_LPUART1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_I2C3_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_I2C3_Pos }, /**< GTZC_SOURCE_I2C3 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_I2C4_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_I2C4_Pos }, /**< GTZC_SOURCE_I2C4 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPTIM1_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPTIM1_Pos }, /**< GTZC_SOURCE_LPTIM1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPTIM3_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPTIM3_Pos }, /**< GTZC_SOURCE_LPTIM3 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPTIM4_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPTIM4_Pos }, /**< GTZC_SOURCE_LPTIM4 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPTIM5_Pos)
    { GTZC_REG_GROUP_2, GTZC_CFGR2_LPTIM5_Pos }, /**< GTZC_SOURCE_LPTIM5 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_LPTIM6_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_LPTIM6_Pos }, /**< GTZC_SOURCE_LPTIM6 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_VREFBUF_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_VREFBUF_Pos }, /**< GTZC_SOURCE_VREFBUF */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_I3C2_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_I3C2_Pos }, /**< GTZC_SOURCE_I3C2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_CCB_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_CCB_Pos }, /**< GTZC_SOURCE_CCB */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OCTOSPIM_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OCTOSPIM_Pos }, /**< GTZC_SOURCE_OCTOSPIM */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ADC3_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ADC3_Pos }, /**< GTZC_SOURCE_ADC3 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ADF1_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ADF1_Pos }, /**< GTZC_SOURCE_ADF1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_CRC_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_CRC_Pos }, /**< GTZC_SOURCE_CRC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_CORDIC_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_CORDIC_Pos }, /**< GTZC_SOURCE_CORDIC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_FMAC_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_FMAC_Pos }, /**< GTZC_SOURCE_FMAC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ETHERNET_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ETHERNET_Pos }, /**< GTZC_SOURCE_ETHERNET */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ICACHE_REG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ICACHE_REG_Pos }, /**< GTZC_SOURCE_ICACHE_REG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_DCACHE1_REG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_DCACHE1_REG_Pos }, /**< GTZC_SOURCE_DCACHE1_REG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ADC_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_ADC_Pos }, /**< GTZC_SOURCE_ADC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_DCMI_PSSI_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_DCMI_PSSI_Pos }, /**< GTZC_SOURCE_DCMI_PSSI */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_AES_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_AES_Pos }, /**< GTZC_SOURCE_AES */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_HASH_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_HASH_Pos }, /**< GTZC_SOURCE_HASH */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_RNG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_RNG_Pos }, /**< GTZC_SOURCE_RNG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_SAES_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_SAES_Pos }, /**< GTZC_SOURCE_SAES */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_PKA_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_PKA_Pos }, /**< GTZC_SOURCE_PKA */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_SDMMC1_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_SDMMC1_Pos }, /**< GTZC_SOURCE_SDMMC1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_SDMMC2_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_SDMMC2_Pos }, /**< GTZC_SOURCE_SDMMC2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_FMC_REG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_FMC_REG_Pos }, /**< GTZC_SOURCE_FMC_REG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OCTOSPI1_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OCTOSPI1_Pos }, /**< GTZC_SOURCE_OCTOSPI1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OCTOSPI2_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OCTOSPI2_Pos }, /**< GTZC_SOURCE_OCTOSPI2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_RAMCFG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_RAMCFG_Pos }, /**< GTZC_SOURCE_RAMCFG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_MDF1_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_MDF1_Pos }, /**< GTZC_SOURCE_MDF1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_DMA2D_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_DMA2D_Pos }, /**< GTZC_SOURCE_DMA2D */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_JPEG_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_JPEG_Pos }, /**< GTZC_SOURCE_JPEG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OTGHS_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OTGHS_Pos }, /**< GTZC_SOURCE_OTGHS */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OTGFS_Pos)
    { GTZC_REG_GROUP_3, GTZC_CFGR3_OTGFS_Pos }, /**< GTZC_SOURCE_OTGFS */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_GPDMA1_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_GPDMA1_Pos }, /**< GTZC_SOURCE_GPDMA1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_GPDMA2_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_GPDMA2_Pos }, /**< GTZC_SOURCE_GPDMA2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_FLASH_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_FLASH_Pos }, /**< GTZC_SOURCE_FLASH */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_FLASH_REG_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_FLASH_REG_Pos }, /**< GTZC_SOURCE_FLASH_REG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_OTFDEC1_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_OTFDEC1_Pos }, /**< GTZC_SOURCE_OTFDEC1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_OTFDEC2_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_OTFDEC2_Pos }, /**< GTZC_SOURCE_OTFDEC2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SBS_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_SBS_Pos }, /**< GTZC_SOURCE_SBS */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_RTC_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_RTC_Pos }, /**< GTZC_SOURCE_RTC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_TAMP_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_TAMP_Pos }, /**< GTZC_SOURCE_TAMP */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_PWR_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_PWR_Pos }, /**< GTZC_SOURCE_PWR */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_RCC_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_RCC_Pos }, /**< GTZC_SOURCE_RCC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_EXTI_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_EXTI_Pos }, /**< GTZC_SOURCE_EXTI */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_PLAY1_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_PLAY1_Pos }, /**< GTZC_SOURCE_PLAY1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_TZSC_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_TZSC_Pos }, /**< GTZC_SOURCE_TZSC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_TZIC_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_TZIC_Pos }, /**< GTZC_SOURCE_TZIC */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_OCTOSPI1_MEM_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_OCTOSPI1_MEM_Pos }, /**< GTZC_SOURCE_OCTOSPI1_MEM */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_FMC_MEM_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_FMC_MEM_Pos }, /**< GTZC_SOURCE_FMC_MEM */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_BKPSRAM_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_BKPSRAM_Pos }, /**< GTZC_SOURCE_BKPSRAM */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_OCTOSPI2_MEM_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_OCTOSPI2_MEM_Pos }, /**< GTZC_SOURCE_OCTOSPI2_MEM */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM4_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_SRAM4_Pos }, /**< GTZC_SOURCE_SRAM4 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB4_REG_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_MPCBB4_REG_Pos }, /**< GTZC_SOURCE_MPCBB4_REG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM1_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_SRAM1_Pos }, /**< GTZC_SOURCE_SRAM1 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB1_REG_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_MPCBB1_REG_Pos }, /**< GTZC_SOURCE_MPCBB1_REG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM2_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_SRAM2_Pos }, /**< GTZC_SOURCE_SRAM2 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB2_REG_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_MPCBB2_REG_Pos }, /**< GTZC_SOURCE_MPCBB2_REG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM3_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_SRAM3_Pos }, /**< GTZC_SOURCE_SRAM3 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB3_REG_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_MPCBB3_REG_Pos }, /**< GTZC_SOURCE_MPCBB3_REG */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM5_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_SRAM5_Pos }, /**< GTZC_SOURCE_SRAM5 */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB5_REG_Pos)
    { GTZC_REG_GROUP_4, GTZC_CFGR4_MPCBB5_REG_Pos }, /**< GTZC_SOURCE_MPCBB5_REG */
#endif
};

_Static_assert( ( sizeof( gtzc_SourceBitPos ) / sizeof( gtzc_BitPos_t ) ) == GTZC_SOURCE_CNT,
                 "Gtzc_Reg: gtzc_SourceBitPos has incorrect size." );
#endif /* GTZC_TZIC1 */

/* ========================== PRIVATE FUNCTIONS ============================== */

/**
 * \brief Gets the base address of the block a register belongs to
 *
 * \param block   [in] : Block of the controller.
 * \param regInst [in] : Instance (SRAM of an MPCBB register), ignored by the other blocks.
 *
 * \return Base address of the block, GTZC_NULL_PTR for an invalid block or instance.
 */
static uint8_t * Gtzc_Reg_GetBase( gtzc_RegBlock_t block, gtzc_RegInst_t regInst )
{
    uint8_t * base = GTZC_NULL_PTR;

    if( GTZC_BLOCK_MPCBB == block )
    {
        if( GTZC_SRAM_CNT > regInst )
        {
            base = (uint8_t *)gtzc_MpcbbBase[ regInst ];
        }
        else
        {
            /* Invalid instance, no address is built */
            base = GTZC_NULL_PTR;
        }
    }
#if defined(GTZC_TZIC1)
    else if( GTZC_BLOCK_TZIC == block )
    {
        base = (uint8_t *)GTZC_TZIC1;
    }
#endif /* GTZC_TZIC1 */
    else if( GTZC_BLOCK_CNT > block )
    {
        base = (uint8_t *)GTZC_TZSC1;
    }
    else
    {
        /* Invalid block, no address is built */
        base = GTZC_NULL_PTR;
    }

    return ( base );
}


/**
 * \brief Builds the address of a register
 *
 * \param regId   [in] : Register array identification.
 * \param regInst [in] : Instance of the register array (SRAM or region).
 * \param regIdx  [in] : Index of the register inside the array.
 *
 * \return Address of the register, GTZC_NULL_PTR for an invalid parameter.
 */
static volatile uint32_t * Gtzc_Reg_GetAddr( gtzc_RegId_t regId, gtzc_RegInst_t regInst, gtzc_RegIdx_t regIdx )
{
    volatile uint32_t * regAddr = GTZC_NULL_PTR;

    if( GTZC_REG_CNT > regId )
    {
        const gtzc_RegDesc_t * regDesc = &gtzc_RegDesc[ regId ];

        if( ( regDesc->InstCnt > regInst ) &&
            ( regDesc->IdxCnt  > regIdx  )    )
        {
            uint8_t * base   = Gtzc_Reg_GetBase( regDesc->Block, regInst );
            uint32_t  offset = regDesc->Offset + ( regIdx * (uint32_t)sizeof( uint32_t ) );

            if( GTZC_BLOCK_WM_CFG == regDesc->Block )
            {
                offset = gtzc_RegionOffset[ regInst ].CfgOffset;
            }
            else if( GTZC_BLOCK_WM_R == regDesc->Block )
            {
                offset = gtzc_RegionOffset[ regInst ].ROffset;
            }
            else
            {
                /* The offset of the array item is already built */
            }

            if( GTZC_NULL_PTR != base )
            {
                regAddr = (volatile uint32_t *)( base + offset );
            }
            else
            {
                /* No block address, no register address */
                regAddr = GTZC_NULL_PTR;
            }
        }
        else
        {
            /* Invalid instance or index, no address is built */
            regAddr = GTZC_NULL_PTR;
        }
    }
    else
    {
        /* Invalid register ID, no address is built */
        regAddr = GTZC_NULL_PTR;
    }

    return ( regAddr );
}

/* ========================= EXPORTED FUNCTIONS =============================== */

/**
 * \brief Sets the register bit(s) with the given mask.
 *
 * \param regId   [in] : Register array ID
 * \param regInst [in] : Instance of the register array
 * \param regIdx  [in] : Index of the register inside the array
 * \param bitMask [in] : Mask to apply to the register
 */
void Gtzc_Set_RegBit( gtzc_RegId_t regId, gtzc_RegInst_t regInst, gtzc_RegIdx_t regIdx, uint32_t bitMask )
{
    volatile uint32_t *regAddr = Gtzc_Reg_GetAddr( regId, regInst, regIdx );

    if( GTZC_NULL_PTR != regAddr )
    {
        *regAddr |= bitMask;
    }
    else
    {
        /* Invalid register, no action required */
    }
}


/**
 * \brief Resets the register bit(s) with the given mask.
 *
 * \param regId   [in] : Register array ID
 * \param regInst [in] : Instance of the register array
 * \param regIdx  [in] : Index of the register inside the array
 * \param bitMask [in] : Mask to apply to the register
 */
void Gtzc_Reset_RegBit( gtzc_RegId_t regId, gtzc_RegInst_t regInst, gtzc_RegIdx_t regIdx, uint32_t bitMask )
{
    volatile uint32_t *regAddr = Gtzc_Reg_GetAddr( regId, regInst, regIdx );

    if( GTZC_NULL_PTR != regAddr )
    {
        *regAddr &= ~bitMask;
    }
    else
    {
        /* Invalid register, no action required */
    }
}


/**
 * \brief Gets the register bit(s) value with the given mask.
 *
 * \param regId   [in] : Register array ID
 * \param regInst [in] : Instance of the register array
 * \param regIdx  [in] : Index of the register inside the array
 * \param bitMask [in] : Mask to apply to the register
 *
 * \return Register bit value with applied mask, GTZC_REG_BITS_CLEAR for an invalid register.
 */
uint32_t Gtzc_Get_RegBit( gtzc_RegId_t regId, gtzc_RegInst_t regInst, gtzc_RegIdx_t regIdx, uint32_t bitMask )
{
    volatile uint32_t *regAddr  = Gtzc_Reg_GetAddr( regId, regInst, regIdx );
    uint32_t            retValue = GTZC_REG_BITS_CLEAR;

    if( GTZC_NULL_PTR != regAddr )
    {
        retValue = ( *regAddr & bitMask );
    }
    else
    {
        /* Invalid register, no bit is set */
        retValue = GTZC_REG_BITS_CLEAR;
    }

    return ( retValue );
}


/**
 * \brief Updates the register value with the given mask and value.
 *
 * \param regId    [in] : Register array ID
 * \param regInst  [in] : Instance of the register array
 * \param regIdx   [in] : Index of the register inside the array
 * \param regMask  [in] : Mask to apply to the register
 * \param regValue [in] : Value to set in the register
 */
void Gtzc_Set_RegVal( gtzc_RegId_t regId,
                      gtzc_RegInst_t regInst,
                      gtzc_RegIdx_t regIdx,
                      uint32_t regMask,
                      uint32_t regValue )
{
    volatile uint32_t *regAddr = Gtzc_Reg_GetAddr( regId, regInst, regIdx );

    if( GTZC_NULL_PTR != regAddr )
    {
        *regAddr = ( ( *regAddr & ~regMask ) | ( regValue & regMask ) );
    }
    else
    {
        /* Invalid register, no action required */
    }
}


/**
 * \brief Gets the register value with the given mask.
 *
 * \param regId   [in] : Register array ID
 * \param regInst [in] : Instance of the register array
 * \param regIdx  [in] : Index of the register inside the array
 * \param regMask [in] : Mask to apply to the register
 *
 * \return Register value with applied mask, GTZC_REG_BITS_CLEAR for an invalid register.
 */
uint32_t Gtzc_Get_RegVal( gtzc_RegId_t regId, gtzc_RegInst_t regInst, gtzc_RegIdx_t regIdx, uint32_t regMask )
{
    return ( Gtzc_Get_RegBit( regId, regInst, regIdx, regMask ) );
}


/**
 * \brief Writes the whole register (the flag clear and the set-only lock registers).
 *
 * \param regId    [in] : Register array ID
 * \param regInst  [in] : Instance of the register array
 * \param regIdx   [in] : Index of the register inside the array
 * \param regValue [in] : Value to write to the register
 */
void Gtzc_Write_RegVal( gtzc_RegId_t regId, gtzc_RegInst_t regInst, gtzc_RegIdx_t regIdx, uint32_t regValue )
{
    volatile uint32_t *regAddr = Gtzc_Reg_GetAddr( regId, regInst, regIdx );

    if( GTZC_NULL_PTR != regAddr )
    {
        *regAddr = regValue;
    }
    else
    {
        /* Invalid register, no action required */
    }
}


/**
 * \brief Gets the register group and the bit mask of a peripheral.
 *
 * \param periph  [in]  : Peripheral.
 * \param regIdx  [out] : Group (index of the TZSC register) of the peripheral.
 * \param bitMask [out] : Bit mask of the peripheral inside the register.
 *
 * \return GTZC_REQUEST_OK, GTZC_REQUEST_ERROR for an invalid peripheral or a null pointer.
 */
gtzc_RequestState_t Gtzc_Get_PeriphBit( gtzc_Periph_t periph, gtzc_RegIdx_t * const regIdx, uint32_t * const bitMask )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( ( GTZC_PERIPH_CNT >  periph  ) &&
        ( GTZC_NULL_PTR   != regIdx  ) &&
        ( GTZC_NULL_PTR   != bitMask )    )
    {
        *regIdx  = (gtzc_RegIdx_t)gtzc_PeriphBitPos[ periph ].Group;
        *bitMask = ( 1u << gtzc_PeriphBitPos[ periph ].BitPos );
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Gets the register group and the bit mask of an illegal access source.
 *
 * \param source  [in]  : Illegal access source.
 * \param regIdx  [out] : Group (index of the TZIC register) of the source.
 * \param bitMask [out] : Bit mask of the source inside the register.
 *
 * \return GTZC_REQUEST_OK, GTZC_REQUEST_ERROR for an invalid source or a null pointer (every source on the
 *         line without the TZIC).
 */
gtzc_RequestState_t Gtzc_Get_SourceBit( gtzc_IllegalSource_t source,
                                        gtzc_RegIdx_t * const regIdx,
                                        uint32_t * const bitMask )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

#if defined(GTZC_TZIC1)
    if( ( GTZC_SOURCE_CNT >  source  ) &&
        ( GTZC_NULL_PTR   != regIdx  ) &&
        ( GTZC_NULL_PTR   != bitMask )    )
    {
        *regIdx  = (gtzc_RegIdx_t)gtzc_SourceBitPos[ source ].Group;
        *bitMask = ( 1u << gtzc_SourceBitPos[ source ].BitPos );
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = GTZC_REQUEST_ERROR;
    }
#else
    /* No illegal access controller on the device line */
    (void)source;
    (void)regIdx;
    (void)bitMask;
    retState = GTZC_REQUEST_ERROR;
#endif /* GTZC_TZIC1 */

    return ( retState );
}
