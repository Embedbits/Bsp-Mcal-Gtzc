/**
 * \author Mr.Nobody
 * \file Gtzc_Types.h
 * \ingroup Gtzc
 * \brief Gtzc module global types definition
 *
 * This file contains the types definitions used across the module and are
 * available for other modules through Port file.
 *
 */

/**
 * \defgroup Gtzc Gtzc
 * \brief Gtzc module (global TrustZone controller / global privilege controller)
 */

#ifndef GTZC_GTZC_TYPES_H
#define GTZC_GTZC_TYPES_H
/* ============================== INCLUDES ================================== */
#include "stdint.h"                         /* Module types definition        */
#include "Stm32.h"                          /* CMSIS device line selection    */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Null pointer definition */
#define GTZC_NULL_PTR                        ( ( void* ) 0u )

/** Size of one block of the block based SRAM protection (MPCBB) in bytes, the same on all STM32H5 lines */
#define GTZC_SRAM_BLOCK_SIZE_BYTE            ( 512u )

/** Interrupt priority value of \ref gtzc_Config_t::IrqPriority that does not enable the illegal access interrupt:
 *  the events are reported by \ref Gtzc_Task (polled mode) */
#define GTZC_IRQ_PRIORITY_POLLED             ( 0xFFFFFFFFu )

/* ========================== EXPORTED MACROS =============================== */

/* ============================== TYPEDEFS ================================== */

/** \brief Type signaling major version of SW module */
typedef uint8_t gtzc_MajorVersion_t;


/** \brief Type signaling minor version of SW module */
typedef uint8_t gtzc_MinorVersion_t;


/** \brief Type signaling patch version of SW module */
typedef uint8_t gtzc_PatchVersion_t;


/** \brief Type signaling actual version of SW module */
typedef struct
{
    gtzc_MajorVersion_t Major; /**< Major version */
    gtzc_MinorVersion_t Minor; /**< Minor version */
    gtzc_PatchVersion_t Patch; /**< Patch version */
}   gtzc_ModuleVersion_t;


/** Function status enumeration */
typedef enum
{
    GTZC_FUNCTION_INACTIVE = 0u, /**< Function status is inactive */
    GTZC_FUNCTION_ACTIVE         /**< Function status is active   */
}   gtzc_FunctionState_t;


/** Enumeration used to signal request processing state */
typedef enum
{
    GTZC_REQUEST_ERROR = 0u, /**< Processing request failed  */
    GTZC_REQUEST_OK          /**< Processing request succeed */
}   gtzc_RequestState_t;


/** Flag states enumeration */
typedef enum
{
    GTZC_FLAG_INACTIVE = 0u, /**< Inactive flag state */
    GTZC_FLAG_ACTIVE         /**< Active flag state   */
}   gtzc_FlagState_t;


/** \brief Security attribute of a peripheral, of an SRAM block or of a watermark region */
typedef enum
{
    GTZC_NON_SECURE = 0u, /**< Nonsecure access only (the reset state when the TrustZone is disabled) */
    GTZC_SECURE           /**< Secure access only (the reset state of the memories when the TrustZone is enabled) */
}   gtzc_Security_t;


/** \brief Privilege attribute of a peripheral, of an SRAM block or of a watermark region */
typedef enum
{
    GTZC_UNPRIVILEGED = 0u, /**< Privileged and unprivileged access */
    GTZC_PRIVILEGED         /**< Privileged access only             */
}   gtzc_Privilege_t;


/**
 * \brief List of the peripherals with a security and a privilege attribute (TZSC) available on the device line
 *
 * The peripherals which are always secure (RCC, PWR, FLASH, ...) and the memories are only sources of the
 * illegal access reports, see \ref gtzc_IllegalSource_t.
 */
typedef enum
{
#if defined(GTZC_CFGR1_TIM2_Pos)
    GTZC_PERIPH_TIM2        = 0u, /**< TIM2 (TZSC register group 1, bit 0) */
#endif
#if defined(GTZC_CFGR1_TIM3_Pos)
    GTZC_PERIPH_TIM3            , /**< TIM3 (TZSC register group 1, bit 1) */
#endif
#if defined(GTZC_CFGR1_TIM4_Pos)
    GTZC_PERIPH_TIM4            , /**< TIM4 (TZSC register group 1, bit 2) */
#endif
#if defined(GTZC_CFGR1_TIM5_Pos)
    GTZC_PERIPH_TIM5            , /**< TIM5 (TZSC register group 1, bit 3) */
#endif
#if defined(GTZC_CFGR1_TIM6_Pos)
    GTZC_PERIPH_TIM6            , /**< TIM6 (TZSC register group 1, bit 4) */
#endif
#if defined(GTZC_CFGR1_TIM7_Pos)
    GTZC_PERIPH_TIM7            , /**< TIM7 (TZSC register group 1, bit 5) */
#endif
#if defined(GTZC_CFGR1_TIM12_Pos)
    GTZC_PERIPH_TIM12           , /**< TIM12 (TZSC register group 1, bit 6) */
#endif
#if defined(GTZC_CFGR1_TIM13_Pos)
    GTZC_PERIPH_TIM13           , /**< TIM13 (TZSC register group 1, bit 7) */
#endif
#if defined(GTZC_CFGR1_TIM14_Pos)
    GTZC_PERIPH_TIM14           , /**< TIM14 (TZSC register group 1, bit 8) */
#endif
#if defined(GTZC_CFGR1_WWDG_Pos)
    GTZC_PERIPH_WWDG            , /**< WWDG (TZSC register group 1, bit 9) */
#endif
#if defined(GTZC_CFGR1_IWDG_Pos)
    GTZC_PERIPH_IWDG            , /**< IWDG (TZSC register group 1, bit 10) */
#endif
#if defined(GTZC_CFGR1_SPI2_Pos)
    GTZC_PERIPH_SPI2            , /**< SPI2 (TZSC register group 1, bit 11) */
#endif
#if defined(GTZC_CFGR1_SPI3_Pos)
    GTZC_PERIPH_SPI3            , /**< SPI3 (TZSC register group 1, bit 12) */
#endif
#if defined(GTZC_CFGR1_USART2_Pos)
    GTZC_PERIPH_USART2          , /**< USART2 (TZSC register group 1, bit 13) */
#endif
#if defined(GTZC_CFGR1_USART3_Pos)
    GTZC_PERIPH_USART3          , /**< USART3 (TZSC register group 1, bit 14) */
#endif
#if defined(GTZC_CFGR1_UART4_Pos)
    GTZC_PERIPH_UART4           , /**< UART4 (TZSC register group 1, bit 15) */
#endif
#if defined(GTZC_CFGR1_UART5_Pos)
    GTZC_PERIPH_UART5           , /**< UART5 (TZSC register group 1, bit 16) */
#endif
#if defined(GTZC_CFGR1_I2C1_Pos)
    GTZC_PERIPH_I2C1            , /**< I2C1 (TZSC register group 1, bit 17) */
#endif
#if defined(GTZC_CFGR1_I2C2_Pos)
    GTZC_PERIPH_I2C2            , /**< I2C2 (TZSC register group 1, bit 18) */
#endif
#if defined(GTZC_CFGR1_I3C1_Pos)
    GTZC_PERIPH_I3C1            , /**< I3C1 (TZSC register group 1, bit 19) */
#endif
#if defined(GTZC_CFGR1_CRS_Pos)
    GTZC_PERIPH_CRS             , /**< CRS (TZSC register group 1, bit 20) */
#endif
#if defined(GTZC_CFGR1_USART6_Pos)
    GTZC_PERIPH_USART6          , /**< USART6 (TZSC register group 1, bit 21) */
#endif
#if defined(GTZC_CFGR1_USART10_Pos)
    GTZC_PERIPH_USART10         , /**< USART10 (TZSC register group 1, bit 22) */
#endif
#if defined(GTZC_CFGR1_USART11_Pos)
    GTZC_PERIPH_USART11         , /**< USART11 (TZSC register group 1, bit 23) */
#endif
#if defined(GTZC_CFGR1_HDMICEC_Pos)
    GTZC_PERIPH_HDMICEC         , /**< HDMICEC (TZSC register group 1, bit 24) */
#endif
#if defined(GTZC_CFGR1_DAC1_Pos)
    GTZC_PERIPH_DAC1            , /**< DAC1 (TZSC register group 1, bit 25) */
#endif
#if defined(GTZC_CFGR1_UART7_Pos)
    GTZC_PERIPH_UART7           , /**< UART7 (TZSC register group 1, bit 26) */
#endif
#if defined(GTZC_CFGR1_UART8_Pos)
    GTZC_PERIPH_UART8           , /**< UART8 (TZSC register group 1, bit 27) */
#endif
#if defined(GTZC_CFGR1_UART9_Pos)
    GTZC_PERIPH_UART9           , /**< UART9 (TZSC register group 1, bit 28) */
#endif
#if defined(GTZC_CFGR1_UART12_Pos)
    GTZC_PERIPH_UART12          , /**< UART12 (TZSC register group 1, bit 29) */
#endif
#if defined(GTZC_CFGR1_DTS_Pos)
    GTZC_PERIPH_DTS             , /**< DTS (TZSC register group 1, bit 30) */
#endif
#if defined(GTZC_CFGR1_LPTIM2_Pos)
    GTZC_PERIPH_LPTIM2          , /**< LPTIM2 (TZSC register group 1, bit 31) */
#endif
#if defined(GTZC_CFGR2_FDCAN1_Pos)
    GTZC_PERIPH_FDCAN1          , /**< FDCAN1 (TZSC register group 2, bit 0) */
#endif
#if defined(GTZC_CFGR2_FDCAN2_Pos)
    GTZC_PERIPH_FDCAN2          , /**< FDCAN2 (TZSC register group 2, bit 1) */
#endif
#if defined(GTZC_CFGR2_UCPD1_Pos)
    GTZC_PERIPH_UCPD1           , /**< UCPD1 (TZSC register group 2, bit 2) */
#endif
#if defined(GTZC_CFGR2_OPAMP_Pos)
    GTZC_PERIPH_OPAMP           , /**< OPAMP (TZSC register group 2, bit 3) */
#endif
#if defined(GTZC_CFGR2_COMP_Pos)
    GTZC_PERIPH_COMP            , /**< COMP (TZSC register group 2, bit 4) */
#endif
#if defined(GTZC_CFGR2_FDCAN3_Pos)
    GTZC_PERIPH_FDCAN3          , /**< FDCAN3 (TZSC register group 2, bit 5) */
#endif
#if defined(GTZC_CFGR2_TIM1_Pos)
    GTZC_PERIPH_TIM1            , /**< TIM1 (TZSC register group 2, bit 8) */
#endif
#if defined(GTZC_CFGR2_SPI1_Pos)
    GTZC_PERIPH_SPI1            , /**< SPI1 (TZSC register group 2, bit 9) */
#endif
#if defined(GTZC_CFGR2_TIM8_Pos)
    GTZC_PERIPH_TIM8            , /**< TIM8 (TZSC register group 2, bit 10) */
#endif
#if defined(GTZC_CFGR2_USART1_Pos)
    GTZC_PERIPH_USART1          , /**< USART1 (TZSC register group 2, bit 11) */
#endif
#if defined(GTZC_CFGR2_TIM15_Pos)
    GTZC_PERIPH_TIM15           , /**< TIM15 (TZSC register group 2, bit 12) */
#endif
#if defined(GTZC_CFGR2_TIM16_Pos)
    GTZC_PERIPH_TIM16           , /**< TIM16 (TZSC register group 2, bit 13) */
#endif
#if defined(GTZC_CFGR2_TIM17_Pos)
    GTZC_PERIPH_TIM17           , /**< TIM17 (TZSC register group 2, bit 14) */
#endif
#if defined(GTZC_CFGR2_SPI4_Pos)
    GTZC_PERIPH_SPI4            , /**< SPI4 (TZSC register group 2, bit 15) */
#endif
#if defined(GTZC_CFGR2_SPI6_Pos)
    GTZC_PERIPH_SPI6            , /**< SPI6 (TZSC register group 2, bit 16) */
#endif
#if defined(GTZC_CFGR2_SAI1_Pos)
    GTZC_PERIPH_SAI1            , /**< SAI1 (TZSC register group 2, bit 17) */
#endif
#if defined(GTZC_CFGR2_SAI2_Pos)
    GTZC_PERIPH_SAI2            , /**< SAI2 (TZSC register group 2, bit 18) */
#endif
#if defined(GTZC_CFGR2_USB_Pos)
    GTZC_PERIPH_USB             , /**< USB (TZSC register group 2, bit 19) */
#endif
#if defined(GTZC_CFGR2_LTDC_Pos)
    GTZC_PERIPH_LTDC            , /**< LTDC (TZSC register group 2, bit 20) */
#endif
#if defined(GTZC_CFGR2_GFXTIM_Pos)
    GTZC_PERIPH_GFXTIM          , /**< GFXTIM (TZSC register group 2, bit 21) */
#endif
#if defined(GTZC_CFGR2_SPI5_Pos)
    GTZC_PERIPH_SPI5            , /**< SPI5 (TZSC register group 2, bit 24) */
#endif
#if defined(GTZC_CFGR2_LPUART1_Pos)
    GTZC_PERIPH_LPUART1         , /**< LPUART1 (TZSC register group 2, bit 25) */
#endif
#if defined(GTZC_CFGR2_I2C3_Pos)
    GTZC_PERIPH_I2C3            , /**< I2C3 (TZSC register group 2, bit 26) */
#endif
#if defined(GTZC_CFGR2_I2C4_Pos)
    GTZC_PERIPH_I2C4            , /**< I2C4 (TZSC register group 2, bit 27) */
#endif
#if defined(GTZC_CFGR2_LPTIM1_Pos)
    GTZC_PERIPH_LPTIM1          , /**< LPTIM1 (TZSC register group 2, bit 28) */
#endif
#if defined(GTZC_CFGR2_LPTIM3_Pos)
    GTZC_PERIPH_LPTIM3          , /**< LPTIM3 (TZSC register group 2, bit 29) */
#endif
#if defined(GTZC_CFGR2_LPTIM4_Pos)
    GTZC_PERIPH_LPTIM4          , /**< LPTIM4 (TZSC register group 2, bit 30) */
#endif
#if defined(GTZC_CFGR2_LPTIM5_Pos)
    GTZC_PERIPH_LPTIM5          , /**< LPTIM5 (TZSC register group 2, bit 31) */
#endif
#if defined(GTZC_CFGR3_LPTIM6_Pos)
    GTZC_PERIPH_LPTIM6          , /**< LPTIM6 (TZSC register group 3, bit 0) */
#endif
#if defined(GTZC_CFGR3_VREFBUF_Pos)
    GTZC_PERIPH_VREFBUF         , /**< VREFBUF (TZSC register group 3, bit 1) */
#endif
#if defined(GTZC_CFGR3_I3C2_Pos)
    GTZC_PERIPH_I3C2            , /**< I3C2 (TZSC register group 3, bit 2) */
#endif
#if defined(GTZC_CFGR3_CCB_Pos)
    GTZC_PERIPH_CCB             , /**< CCB (TZSC register group 3, bit 4) */
#endif
#if defined(GTZC_CFGR3_OCTOSPIM_Pos)
    GTZC_PERIPH_OCTOSPIM        , /**< OCTOSPIM (TZSC register group 3, bit 5) */
#endif
#if defined(GTZC_CFGR3_ADC3_Pos)
    GTZC_PERIPH_ADC3            , /**< ADC3 (TZSC register group 3, bit 6) */
#endif
#if defined(GTZC_CFGR3_ADF1_Pos)
    GTZC_PERIPH_ADF1            , /**< ADF1 (TZSC register group 3, bit 7) */
#endif
#if defined(GTZC_CFGR3_CRC_Pos)
    GTZC_PERIPH_CRC             , /**< CRC (TZSC register group 3, bit 8) */
#endif
#if defined(GTZC_CFGR3_CORDIC_Pos)
    GTZC_PERIPH_CORDIC          , /**< CORDIC (TZSC register group 3, bit 9) */
#endif
#if defined(GTZC_CFGR3_FMAC_Pos)
    GTZC_PERIPH_FMAC            , /**< FMAC (TZSC register group 3, bit 10) */
#endif
#if defined(GTZC_CFGR3_ETHERNET_Pos)
    GTZC_PERIPH_ETHERNET        , /**< ETHERNET (TZSC register group 3, bit 11) */
#endif
#if defined(GTZC_CFGR3_ICACHE_REG_Pos)
    GTZC_PERIPH_ICACHE_REG      , /**< ICACHE_REG (TZSC register group 3, bit 12) */
#endif
#if defined(GTZC_CFGR3_DCACHE1_REG_Pos)
    GTZC_PERIPH_DCACHE1_REG     , /**< DCACHE1_REG (TZSC register group 3, bit 13) */
#endif
#if defined(GTZC_CFGR3_ADC_Pos)
    GTZC_PERIPH_ADC             , /**< ADC (TZSC register group 3, bit 14) */
#endif
#if defined(GTZC_CFGR3_DCMI_PSSI_Pos)
    GTZC_PERIPH_DCMI_PSSI       , /**< DCMI_PSSI (TZSC register group 3, bit 15) */
#endif
#if defined(GTZC_CFGR3_AES_Pos)
    GTZC_PERIPH_AES             , /**< AES (TZSC register group 3, bit 16) */
#endif
#if defined(GTZC_CFGR3_HASH_Pos)
    GTZC_PERIPH_HASH            , /**< HASH (TZSC register group 3, bit 17) */
#endif
#if defined(GTZC_CFGR3_RNG_Pos)
    GTZC_PERIPH_RNG             , /**< RNG (TZSC register group 3, bit 18) */
#endif
#if defined(GTZC_CFGR3_SAES_Pos)
    GTZC_PERIPH_SAES            , /**< SAES (TZSC register group 3, bit 19) */
#endif
#if defined(GTZC_CFGR3_PKA_Pos)
    GTZC_PERIPH_PKA             , /**< PKA (TZSC register group 3, bit 20) */
#endif
#if defined(GTZC_CFGR3_SDMMC1_Pos)
    GTZC_PERIPH_SDMMC1          , /**< SDMMC1 (TZSC register group 3, bit 21) */
#endif
#if defined(GTZC_CFGR3_SDMMC2_Pos)
    GTZC_PERIPH_SDMMC2          , /**< SDMMC2 (TZSC register group 3, bit 22) */
#endif
#if defined(GTZC_CFGR3_FMC_REG_Pos)
    GTZC_PERIPH_FMC_REG         , /**< FMC_REG (TZSC register group 3, bit 23) */
#endif
#if defined(GTZC_CFGR3_OCTOSPI1_Pos)
    GTZC_PERIPH_OCTOSPI1        , /**< OCTOSPI1 (TZSC register group 3, bit 24) */
#endif
#if defined(GTZC_CFGR3_OCTOSPI2_Pos)
    GTZC_PERIPH_OCTOSPI2        , /**< OCTOSPI2 (TZSC register group 3, bit 25) */
#endif
#if defined(GTZC_CFGR3_RAMCFG_Pos)
    GTZC_PERIPH_RAMCFG          , /**< RAMCFG (TZSC register group 3, bit 26) */
#endif
#if defined(GTZC_CFGR3_MDF1_Pos)
    GTZC_PERIPH_MDF1            , /**< MDF1 (TZSC register group 3, bit 27) */
#endif
#if defined(GTZC_CFGR3_DMA2D_Pos)
    GTZC_PERIPH_DMA2D           , /**< DMA2D (TZSC register group 3, bit 28) */
#endif
#if defined(GTZC_CFGR3_JPEG_Pos)
    GTZC_PERIPH_JPEG            , /**< JPEG (TZSC register group 3, bit 29) */
#endif
#if defined(GTZC_CFGR3_OTGHS_Pos)
    GTZC_PERIPH_OTGHS           , /**< OTGHS (TZSC register group 3, bit 30) */
#endif
#if defined(GTZC_CFGR3_OTGFS_Pos)
    GTZC_PERIPH_OTGFS           , /**< OTGFS (TZSC register group 3, bit 31) */
#endif
    GTZC_PERIPH_CNT               /**< Count of the available peripherals */
}   gtzc_Periph_t;


/**
 * \brief List of the sources of the illegal access reports (TZIC) available on the device line
 *
 * The list is empty (\ref GTZC_SOURCE_CNT is zero) on the line without the TrustZone illegal access
 * controller (STM32H503).
 */
typedef enum
{
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM2_Pos)
    GTZC_SOURCE_TIM2         = 0u, /**< TIM2 (TZIC register group 1, bit 0) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM3_Pos)
    GTZC_SOURCE_TIM3             , /**< TIM3 (TZIC register group 1, bit 1) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM4_Pos)
    GTZC_SOURCE_TIM4             , /**< TIM4 (TZIC register group 1, bit 2) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM5_Pos)
    GTZC_SOURCE_TIM5             , /**< TIM5 (TZIC register group 1, bit 3) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM6_Pos)
    GTZC_SOURCE_TIM6             , /**< TIM6 (TZIC register group 1, bit 4) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM7_Pos)
    GTZC_SOURCE_TIM7             , /**< TIM7 (TZIC register group 1, bit 5) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM12_Pos)
    GTZC_SOURCE_TIM12            , /**< TIM12 (TZIC register group 1, bit 6) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM13_Pos)
    GTZC_SOURCE_TIM13            , /**< TIM13 (TZIC register group 1, bit 7) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_TIM14_Pos)
    GTZC_SOURCE_TIM14            , /**< TIM14 (TZIC register group 1, bit 8) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_WWDG_Pos)
    GTZC_SOURCE_WWDG             , /**< WWDG (TZIC register group 1, bit 9) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_IWDG_Pos)
    GTZC_SOURCE_IWDG             , /**< IWDG (TZIC register group 1, bit 10) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_SPI2_Pos)
    GTZC_SOURCE_SPI2             , /**< SPI2 (TZIC register group 1, bit 11) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_SPI3_Pos)
    GTZC_SOURCE_SPI3             , /**< SPI3 (TZIC register group 1, bit 12) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART2_Pos)
    GTZC_SOURCE_USART2           , /**< USART2 (TZIC register group 1, bit 13) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART3_Pos)
    GTZC_SOURCE_USART3           , /**< USART3 (TZIC register group 1, bit 14) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART4_Pos)
    GTZC_SOURCE_UART4            , /**< UART4 (TZIC register group 1, bit 15) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART5_Pos)
    GTZC_SOURCE_UART5            , /**< UART5 (TZIC register group 1, bit 16) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_I2C1_Pos)
    GTZC_SOURCE_I2C1             , /**< I2C1 (TZIC register group 1, bit 17) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_I2C2_Pos)
    GTZC_SOURCE_I2C2             , /**< I2C2 (TZIC register group 1, bit 18) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_I3C1_Pos)
    GTZC_SOURCE_I3C1             , /**< I3C1 (TZIC register group 1, bit 19) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_CRS_Pos)
    GTZC_SOURCE_CRS              , /**< CRS (TZIC register group 1, bit 20) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART6_Pos)
    GTZC_SOURCE_USART6           , /**< USART6 (TZIC register group 1, bit 21) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART10_Pos)
    GTZC_SOURCE_USART10          , /**< USART10 (TZIC register group 1, bit 22) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_USART11_Pos)
    GTZC_SOURCE_USART11          , /**< USART11 (TZIC register group 1, bit 23) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_HDMICEC_Pos)
    GTZC_SOURCE_HDMICEC          , /**< HDMICEC (TZIC register group 1, bit 24) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_DAC1_Pos)
    GTZC_SOURCE_DAC1             , /**< DAC1 (TZIC register group 1, bit 25) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART7_Pos)
    GTZC_SOURCE_UART7            , /**< UART7 (TZIC register group 1, bit 26) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART8_Pos)
    GTZC_SOURCE_UART8            , /**< UART8 (TZIC register group 1, bit 27) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART9_Pos)
    GTZC_SOURCE_UART9            , /**< UART9 (TZIC register group 1, bit 28) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_UART12_Pos)
    GTZC_SOURCE_UART12           , /**< UART12 (TZIC register group 1, bit 29) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_DTS_Pos)
    GTZC_SOURCE_DTS              , /**< DTS (TZIC register group 1, bit 30) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR1_LPTIM2_Pos)
    GTZC_SOURCE_LPTIM2           , /**< LPTIM2 (TZIC register group 1, bit 31) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_FDCAN1_Pos)
    GTZC_SOURCE_FDCAN1           , /**< FDCAN1 (TZIC register group 2, bit 0) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_FDCAN2_Pos)
    GTZC_SOURCE_FDCAN2           , /**< FDCAN2 (TZIC register group 2, bit 1) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_UCPD1_Pos)
    GTZC_SOURCE_UCPD1            , /**< UCPD1 (TZIC register group 2, bit 2) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_OPAMP_Pos)
    GTZC_SOURCE_OPAMP            , /**< OPAMP (TZIC register group 2, bit 3) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_COMP_Pos)
    GTZC_SOURCE_COMP             , /**< COMP (TZIC register group 2, bit 4) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_FDCAN3_Pos)
    GTZC_SOURCE_FDCAN3           , /**< FDCAN3 (TZIC register group 2, bit 5) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM1_Pos)
    GTZC_SOURCE_TIM1             , /**< TIM1 (TZIC register group 2, bit 8) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SPI1_Pos)
    GTZC_SOURCE_SPI1             , /**< SPI1 (TZIC register group 2, bit 9) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM8_Pos)
    GTZC_SOURCE_TIM8             , /**< TIM8 (TZIC register group 2, bit 10) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_USART1_Pos)
    GTZC_SOURCE_USART1           , /**< USART1 (TZIC register group 2, bit 11) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM15_Pos)
    GTZC_SOURCE_TIM15            , /**< TIM15 (TZIC register group 2, bit 12) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM16_Pos)
    GTZC_SOURCE_TIM16            , /**< TIM16 (TZIC register group 2, bit 13) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_TIM17_Pos)
    GTZC_SOURCE_TIM17            , /**< TIM17 (TZIC register group 2, bit 14) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SPI4_Pos)
    GTZC_SOURCE_SPI4             , /**< SPI4 (TZIC register group 2, bit 15) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SPI6_Pos)
    GTZC_SOURCE_SPI6             , /**< SPI6 (TZIC register group 2, bit 16) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SAI1_Pos)
    GTZC_SOURCE_SAI1             , /**< SAI1 (TZIC register group 2, bit 17) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SAI2_Pos)
    GTZC_SOURCE_SAI2             , /**< SAI2 (TZIC register group 2, bit 18) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_USB_Pos)
    GTZC_SOURCE_USB              , /**< USB (TZIC register group 2, bit 19) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LTDC_Pos)
    GTZC_SOURCE_LTDC             , /**< LTDC (TZIC register group 2, bit 20) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_GFXTIM_Pos)
    GTZC_SOURCE_GFXTIM           , /**< GFXTIM (TZIC register group 2, bit 21) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_SPI5_Pos)
    GTZC_SOURCE_SPI5             , /**< SPI5 (TZIC register group 2, bit 24) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPUART1_Pos)
    GTZC_SOURCE_LPUART1          , /**< LPUART1 (TZIC register group 2, bit 25) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_I2C3_Pos)
    GTZC_SOURCE_I2C3             , /**< I2C3 (TZIC register group 2, bit 26) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_I2C4_Pos)
    GTZC_SOURCE_I2C4             , /**< I2C4 (TZIC register group 2, bit 27) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPTIM1_Pos)
    GTZC_SOURCE_LPTIM1           , /**< LPTIM1 (TZIC register group 2, bit 28) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPTIM3_Pos)
    GTZC_SOURCE_LPTIM3           , /**< LPTIM3 (TZIC register group 2, bit 29) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPTIM4_Pos)
    GTZC_SOURCE_LPTIM4           , /**< LPTIM4 (TZIC register group 2, bit 30) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR2_LPTIM5_Pos)
    GTZC_SOURCE_LPTIM5           , /**< LPTIM5 (TZIC register group 2, bit 31) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_LPTIM6_Pos)
    GTZC_SOURCE_LPTIM6           , /**< LPTIM6 (TZIC register group 3, bit 0) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_VREFBUF_Pos)
    GTZC_SOURCE_VREFBUF          , /**< VREFBUF (TZIC register group 3, bit 1) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_I3C2_Pos)
    GTZC_SOURCE_I3C2             , /**< I3C2 (TZIC register group 3, bit 2) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_CCB_Pos)
    GTZC_SOURCE_CCB              , /**< CCB (TZIC register group 3, bit 4) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OCTOSPIM_Pos)
    GTZC_SOURCE_OCTOSPIM         , /**< OCTOSPIM (TZIC register group 3, bit 5) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ADC3_Pos)
    GTZC_SOURCE_ADC3             , /**< ADC3 (TZIC register group 3, bit 6) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ADF1_Pos)
    GTZC_SOURCE_ADF1             , /**< ADF1 (TZIC register group 3, bit 7) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_CRC_Pos)
    GTZC_SOURCE_CRC              , /**< CRC (TZIC register group 3, bit 8) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_CORDIC_Pos)
    GTZC_SOURCE_CORDIC           , /**< CORDIC (TZIC register group 3, bit 9) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_FMAC_Pos)
    GTZC_SOURCE_FMAC             , /**< FMAC (TZIC register group 3, bit 10) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ETHERNET_Pos)
    GTZC_SOURCE_ETHERNET         , /**< ETHERNET (TZIC register group 3, bit 11) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ICACHE_REG_Pos)
    GTZC_SOURCE_ICACHE_REG       , /**< ICACHE_REG (TZIC register group 3, bit 12) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_DCACHE1_REG_Pos)
    GTZC_SOURCE_DCACHE1_REG      , /**< DCACHE1_REG (TZIC register group 3, bit 13) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_ADC_Pos)
    GTZC_SOURCE_ADC              , /**< ADC (TZIC register group 3, bit 14) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_DCMI_PSSI_Pos)
    GTZC_SOURCE_DCMI_PSSI        , /**< DCMI_PSSI (TZIC register group 3, bit 15) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_AES_Pos)
    GTZC_SOURCE_AES              , /**< AES (TZIC register group 3, bit 16) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_HASH_Pos)
    GTZC_SOURCE_HASH             , /**< HASH (TZIC register group 3, bit 17) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_RNG_Pos)
    GTZC_SOURCE_RNG              , /**< RNG (TZIC register group 3, bit 18) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_SAES_Pos)
    GTZC_SOURCE_SAES             , /**< SAES (TZIC register group 3, bit 19) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_PKA_Pos)
    GTZC_SOURCE_PKA              , /**< PKA (TZIC register group 3, bit 20) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_SDMMC1_Pos)
    GTZC_SOURCE_SDMMC1           , /**< SDMMC1 (TZIC register group 3, bit 21) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_SDMMC2_Pos)
    GTZC_SOURCE_SDMMC2           , /**< SDMMC2 (TZIC register group 3, bit 22) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_FMC_REG_Pos)
    GTZC_SOURCE_FMC_REG          , /**< FMC_REG (TZIC register group 3, bit 23) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OCTOSPI1_Pos)
    GTZC_SOURCE_OCTOSPI1         , /**< OCTOSPI1 (TZIC register group 3, bit 24) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OCTOSPI2_Pos)
    GTZC_SOURCE_OCTOSPI2         , /**< OCTOSPI2 (TZIC register group 3, bit 25) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_RAMCFG_Pos)
    GTZC_SOURCE_RAMCFG           , /**< RAMCFG (TZIC register group 3, bit 26) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_MDF1_Pos)
    GTZC_SOURCE_MDF1             , /**< MDF1 (TZIC register group 3, bit 27) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_DMA2D_Pos)
    GTZC_SOURCE_DMA2D            , /**< DMA2D (TZIC register group 3, bit 28) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_JPEG_Pos)
    GTZC_SOURCE_JPEG             , /**< JPEG (TZIC register group 3, bit 29) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OTGHS_Pos)
    GTZC_SOURCE_OTGHS            , /**< OTGHS (TZIC register group 3, bit 30) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR3_OTGFS_Pos)
    GTZC_SOURCE_OTGFS            , /**< OTGFS (TZIC register group 3, bit 31) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_GPDMA1_Pos)
    GTZC_SOURCE_GPDMA1           , /**< GPDMA1 (TZIC register group 4, bit 0) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_GPDMA2_Pos)
    GTZC_SOURCE_GPDMA2           , /**< GPDMA2 (TZIC register group 4, bit 1) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_FLASH_Pos)
    GTZC_SOURCE_FLASH            , /**< FLASH (TZIC register group 4, bit 2) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_FLASH_REG_Pos)
    GTZC_SOURCE_FLASH_REG        , /**< FLASH_REG (TZIC register group 4, bit 3) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_OTFDEC1_Pos)
    GTZC_SOURCE_OTFDEC1          , /**< OTFDEC1 (TZIC register group 4, bit 4) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_OTFDEC2_Pos)
    GTZC_SOURCE_OTFDEC2          , /**< OTFDEC2 (TZIC register group 4, bit 5) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SBS_Pos)
    GTZC_SOURCE_SBS              , /**< SBS (TZIC register group 4, bit 6) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_RTC_Pos)
    GTZC_SOURCE_RTC              , /**< RTC (TZIC register group 4, bit 7) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_TAMP_Pos)
    GTZC_SOURCE_TAMP             , /**< TAMP (TZIC register group 4, bit 8) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_PWR_Pos)
    GTZC_SOURCE_PWR              , /**< PWR (TZIC register group 4, bit 9) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_RCC_Pos)
    GTZC_SOURCE_RCC              , /**< RCC (TZIC register group 4, bit 10) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_EXTI_Pos)
    GTZC_SOURCE_EXTI             , /**< EXTI (TZIC register group 4, bit 11) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_PLAY1_Pos)
    GTZC_SOURCE_PLAY1            , /**< PLAY1 (TZIC register group 4, bit 12) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_TZSC_Pos)
    GTZC_SOURCE_TZSC             , /**< TZSC (TZIC register group 4, bit 16) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_TZIC_Pos)
    GTZC_SOURCE_TZIC             , /**< TZIC (TZIC register group 4, bit 17) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_OCTOSPI1_MEM_Pos)
    GTZC_SOURCE_OCTOSPI1_MEM     , /**< OCTOSPI1_MEM (TZIC register group 4, bit 18) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_FMC_MEM_Pos)
    GTZC_SOURCE_FMC_MEM          , /**< FMC_MEM (TZIC register group 4, bit 19) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_BKPSRAM_Pos)
    GTZC_SOURCE_BKPSRAM          , /**< BKPSRAM (TZIC register group 4, bit 20) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_OCTOSPI2_MEM_Pos)
    GTZC_SOURCE_OCTOSPI2_MEM     , /**< OCTOSPI2_MEM (TZIC register group 4, bit 21) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM4_Pos)
    GTZC_SOURCE_SRAM4            , /**< SRAM4 (TZIC register group 4, bit 22) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB4_REG_Pos)
    GTZC_SOURCE_MPCBB4_REG       , /**< MPCBB4_REG (TZIC register group 4, bit 23) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM1_Pos)
    GTZC_SOURCE_SRAM1            , /**< SRAM1 (TZIC register group 4, bit 24) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB1_REG_Pos)
    GTZC_SOURCE_MPCBB1_REG       , /**< MPCBB1_REG (TZIC register group 4, bit 25) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM2_Pos)
    GTZC_SOURCE_SRAM2            , /**< SRAM2 (TZIC register group 4, bit 26) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB2_REG_Pos)
    GTZC_SOURCE_MPCBB2_REG       , /**< MPCBB2_REG (TZIC register group 4, bit 27) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM3_Pos)
    GTZC_SOURCE_SRAM3            , /**< SRAM3 (TZIC register group 4, bit 28) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB3_REG_Pos)
    GTZC_SOURCE_MPCBB3_REG       , /**< MPCBB3_REG (TZIC register group 4, bit 29) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_SRAM5_Pos)
    GTZC_SOURCE_SRAM5            , /**< SRAM5 (TZIC register group 4, bit 30) */
#endif
#if defined(GTZC_TZIC1) && \
    defined(GTZC_CFGR4_MPCBB5_REG_Pos)
    GTZC_SOURCE_MPCBB5_REG       , /**< MPCBB5_REG (TZIC register group 4, bit 31) */
#endif
    GTZC_SOURCE_CNT                /**< Count of the available illegal access sources */
}   gtzc_IllegalSource_t;


/**
 * \brief List of the bus masters whose attributes are configured separately from the peripheral attribute
 *
 * The bus masters of the STM32H5 get their attributes either from the peripheral attribute (Ethernet,
 * SDMMC) or from their own registers (GPDMA), so the list is empty on all lines.
 */
typedef enum
{
    GTZC_MASTER_CNT = 0u /**< Count of the available bus masters */
}   gtzc_Master_t;


/** \brief List of the internal SRAMs with the block based protection (MPCBB) available on the device line */
typedef enum
{
#if defined(GTZC_MPCBB1)
    GTZC_SRAM_1 = 0u, /**< SRAM1 (MPCBB1) */
#endif
#if defined(GTZC_MPCBB2)
    GTZC_SRAM_2     , /**< SRAM2 (MPCBB2) */
#endif
#if defined(GTZC_MPCBB3)
    GTZC_SRAM_3     , /**< SRAM3 (MPCBB3) */
#endif
#if defined(GTZC_MPCBB4)
    GTZC_SRAM_4     , /**< SRAM4 (MPCBB4) */
#endif
#if defined(GTZC_MPCBB5)
    GTZC_SRAM_5     , /**< SRAM5 (MPCBB5) */
#endif
    GTZC_SRAM_CNT     /**< Count of the available SRAMs */
}   gtzc_Sram_t;


/**
 * \brief List of the watermark protected regions (MPCWM subregions) available on the device line
 *
 * Every external memory and the backup SRAM has one or two subregions (A and B) inside its window.
 */
typedef enum
{
#if defined(OCTOSPI1)
    GTZC_REGION_OCTOSPI1_A = 0u, /**< OCTOSPI1 memory window, subregion A (MPCWM1) */
    GTZC_REGION_OCTOSPI1_B     , /**< OCTOSPI1 memory window, subregion B (MPCWM1) */
#endif
#if defined(FMC_Bank1_R)
    GTZC_REGION_FMC_NOR_A      , /**< FMC NOR bank, subregion A (MPCWM2)           */
    GTZC_REGION_FMC_NOR_B      , /**< FMC NOR bank, subregion B (MPCWM2)           */
#endif
#if defined(FMC_Bank3_R)
    GTZC_REGION_FMC_NAND       , /**< FMC NAND bank (MPCWM3, subregion A)          */
#endif
#if defined(FMC_Bank5_6_R)
    GTZC_REGION_FMC_SDRAM_1    , /**< FMC SDRAM bank 1 (MPCWM3, subregion B)       */
#endif
    GTZC_REGION_BKPSRAM        , /**< Backup SRAM (MPCWM4, subregion A)            */
#if defined(FMC_Bank5_6_R)
    GTZC_REGION_FMC_SDRAM_2    , /**< FMC SDRAM bank 2 (MPCWM4, subregion B)       */
#endif
#if defined(OCTOSPI2)
    GTZC_REGION_OCTOSPI2_A     , /**< OCTOSPI2 memory window, subregion A (MPCWM5) */
    GTZC_REGION_OCTOSPI2_B     , /**< OCTOSPI2 memory window, subregion B (MPCWM5) */
#endif
    GTZC_REGION_CNT              /**< Count of the available watermark regions     */
}   gtzc_Region_t;


/** \brief Type used to store an address (of an SRAM block, of a watermark region), either alias is accepted */
typedef uint32_t gtzc_Address_t;


/** \brief Type used to store a size in bytes */
typedef uint32_t gtzc_Size_t;


/** \brief Type used to store the index of an SRAM block (counted from the start of the SRAM) */
typedef uint32_t gtzc_BlockIdx_t;


/** \brief Type used to store the number of items of a list */
typedef uint32_t gtzc_ListCnt_t;


/** \brief Interrupt priority type definition */
typedef uint32_t gtzc_IrqPrio_t;


/** \brief Security and privilege attribute pair */
typedef struct
{
    gtzc_Security_t  Security;  /**< Security attribute  */
    gtzc_Privilege_t Privilege; /**< Privilege attribute */
}   gtzc_Attribute_t;


/** \brief Attributes of one peripheral, an item of the table applied by \ref Gtzc_Init */
typedef struct
{
    gtzc_Periph_t    Periph;    /**< Peripheral          */
    gtzc_Security_t  Security;  /**< Security attribute  */
    gtzc_Privilege_t Privilege; /**< Privilege attribute */
}   gtzc_PeriphAttribute_t;


/** \brief Attributes of a range of an SRAM, an item of the table applied by \ref Gtzc_Init */
typedef struct
{
    gtzc_Sram_t      Sram;         /**< SRAM                                                  */
    gtzc_Address_t   StartAddress; /**< First address of the range (either alias)            */
    gtzc_Size_t      Size;         /**< Size of the range in bytes, rounded inwards to blocks */
    gtzc_Security_t  Security;     /**< Security attribute                                    */
    gtzc_Privilege_t Privilege;    /**< Privilege attribute                                   */
}   gtzc_SramRange_t;


/** \brief Configuration of a watermark region */
typedef struct
{
    gtzc_FunctionState_t State;        /**< Active: the subregion is enabled, inactive: it is disabled      */
    gtzc_Address_t       StartAddress; /**< First address of the subregion inside the memory window         */
    gtzc_Size_t          Size;         /**< Size of the subregion in bytes, rounded inwards to the granule  */
    gtzc_Security_t      Security;     /**< Security attribute                                              */
    gtzc_Privilege_t     Privilege;    /**< Privilege attribute                                             */
}   gtzc_RegionConfig_t;


/** \brief One watermark region with its configuration, an item of the table applied by \ref Gtzc_Init */
typedef struct
{
    gtzc_Region_t       Region; /**< Watermark region      */
    gtzc_RegionConfig_t Config; /**< Region configuration  */
}   gtzc_RegionItem_t;


/** \brief State of the configuration locks (set until the next reset) */
typedef struct
{
    gtzc_FunctionState_t Periph;                    /**< The peripheral attributes are locked (TZSC)                */
    gtzc_FunctionState_t Sram[ GTZC_SRAM_CNT ];     /**< Control register and every super-block of the MPCBB locked */
    gtzc_FunctionState_t Region[ GTZC_REGION_CNT ]; /**< The subregion is locked                                    */
}   gtzc_LockState_t;


/** \brief Illegal access callback.
 *
 * Called from interrupt context (or from \ref Gtzc_Task) for every source with a pending illegal access
 * report. The flag of the source is already cleared by the module.
 *
 * \param source [in] : Source of the illegal access.
 */
typedef void ( gtzc_IllegalAccessCallback_t )( gtzc_IllegalSource_t source );


/** \brief Type used to store GTZC configuration */
typedef struct
{
    /** Attributes of the peripherals applied by \ref Gtzc_Init, \ref GTZC_NULL_PTR if the list is empty */
    const gtzc_PeriphAttribute_t * PeriphList;

    /** Number of the items of \ref gtzc_Config_t::PeriphList */
    gtzc_ListCnt_t                 PeriphListCnt;

    /** Attributes of the SRAM ranges applied by \ref Gtzc_Init, \ref GTZC_NULL_PTR if the list is empty */
    const gtzc_SramRange_t *       SramList;

    /** Number of the items of \ref gtzc_Config_t::SramList */
    gtzc_ListCnt_t                 SramListCnt;

    /** Watermark regions applied by \ref Gtzc_Init, \ref GTZC_NULL_PTR if the list is empty */
    const gtzc_RegionItem_t *      RegionList;

    /** Number of the items of \ref gtzc_Config_t::RegionList */
    gtzc_ListCnt_t                 RegionListCnt;

    /** Sources whose illegal access report is enabled by \ref Gtzc_Init, \ref GTZC_NULL_PTR if the list is empty */
    const gtzc_IllegalSource_t *   IllegalAccessList;

    /** Number of the items of \ref gtzc_Config_t::IllegalAccessList */
    gtzc_ListCnt_t                 IllegalAccessListCnt;

    /** Active: the configuration is locked at the end of \ref Gtzc_Init (until the next reset) */
    gtzc_FunctionState_t           ConfigLock;

    /** Illegal access callback (called from the interrupt or from \ref Gtzc_Task), \ref GTZC_NULL_PTR = no report */
    gtzc_IllegalAccessCallback_t * IllegalAccessCallback;

    /** Illegal access interrupt priority (0 - highest priority), \ref GTZC_IRQ_PRIORITY_POLLED reports the events by
     *  \ref Gtzc_Task and does not enable the interrupt */
    gtzc_IrqPrio_t                 IrqPriority;
}   gtzc_Config_t;

/* ========================== EXPORTED VARIABLES ============================ */

/* ========================= EXPORTED FUNCTIONS ============================= */


#endif /* GTZC_GTZC_TYPES_H */
