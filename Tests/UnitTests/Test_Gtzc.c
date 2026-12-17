/**
 * \author Mr.Nobody
 * \file Test_Gtzc.c
 * \ingroup Gtzc
 * \brief Unit tests of the Gtzc module (STM32H5).
 *
 * Gtzc.c and Gtzc_Reg.c are compiled unchanged with the real CMSIS registers emulated by RegMem
 * (plain host memory); Rcc, Nvic and Flash are mocked by CMock. The same source is built twice:
 * the test set "Gtzc" is the nonsecure state build (the project builds), the test set "GtzcSecure"
 * is the secure state build (__ARM_FEATURE_CMSE is defined as 3 for the module and the tests, the
 * module uses the secure register aliases). A test case that needs the secure access (secure state
 * build, line with the TrustZone, TrustZone enabled) is ignored by TEST_IGNORE_MESSAGE in the
 * nonsecure set and a test case of the nonsecure path is ignored in the secure set, because the
 * generated test runner is not preprocessor aware (every case is registered in both sets). On the
 * STM32H503 (privilege controller without the TrustZone) the secure set does not exist and every
 * case that needs a TrustZone register is ignored.
 *
 * \note  Emulated registers are plain RAM: the write protection of the lock bits, the set-only
 *        lock bits and the write-1-to-clear flags (TZIC_FCR) are not emulated. A locked
 *        configuration (writes ignored by the hardware) is emulated by a RegMem model which
 *        restores the register after every store; the model is the only way to reach the
 *        read-back failure of the module. TZIC_SR is preset by the test and is not cleared by a
 *        write to TZIC_FCR (the test checks the value written to TZIC_FCR instead).
 *
 * \note  The interrupt handler of the module is static: it is captured from the Nvic mock stub
 *        (Nvic_Set_PeriphIrq_Handler) and called by the test.
 */

/* ============================= INCLUDES =================================== */
#include "unity.h"                          /* Unity testing framework        */
#include "RegMem.h"                         /* Register memory emulation      */
#include "Stm32.h"                          /* GTZC registers definition      */
#include "Gtzc_Port.h"                      /* Module under test (public)     */
#include "Gtzc.h"                           /* Module under test (private)    */
#include "Gtzc_Reg.h"                       /* Register access (private)      */
#include "MockRcc_Port.h"                   /* RCC module mock                */
#include "MockNvic_Port.h"                  /* NVIC module mock               */
#include "MockFlash_Port.h"                 /* Flash module mock              */
/* ========================== SYMBOLIC CONSTANTS ============================= */

/** Secure access is possible: secure state build on a line with the TrustZone */
#if defined(GTZC_TZIC1) && \
    defined(__ARM_FEATURE_CMSE) && \
    ( 3 == __ARM_FEATURE_CMSE )
#define UT_GTZC_SECURE_ACCESS_POSSIBLE
#endif
/** A source for the tests that expect the error (the STM32H503 has no TZIC and no source item) */
#if defined(GTZC_TZIC1)
#define UT_GTZC_ANY_SOURCE                  GTZC_SOURCE_RNG
#else
#define UT_GTZC_ANY_SOURCE                  GTZC_SOURCE_CNT
#endif /* GTZC_TZIC1 */


/** The registers of the watermark controller are writable: secure access or the privilege controller (no TrustZone) */
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE) || \
    !defined(GTZC_TZIC1)
#define UT_GTZC_REGION_WRITABLE
#endif

/** NVIC priority used by the tests */
#define UT_GTZC_IRQ_PRIO                     ( 5u )

/** A value which is no item of any list or enumeration */
#define UT_GTZC_INVALID_VALUE                ( 99u )

/** Peripherals of the three register groups, present on every line */
#define UT_GTZC_PERIPH_G1                    ( GTZC_PERIPH_TIM2 )
#define UT_GTZC_MASK_G1                      ( GTZC_CFGR1_TIM2_Msk )
#define UT_GTZC_PERIPH_G2                    ( GTZC_PERIPH_USART1 )
#define UT_GTZC_MASK_G2                      ( GTZC_CFGR2_USART1_Msk )
#define UT_GTZC_PERIPH_G3                    ( GTZC_PERIPH_RNG )
#define UT_GTZC_MASK_G3                      ( GTZC_CFGR3_RNG_Msk )

/** Number of the blocks of SRAM2 */
#define UT_GTZC_SRAM2_BLOCKS                 ( SRAM2_SIZE / GTZC_SRAM_BLOCK_SIZE_BYTE )

/** Block inside the first super-block and its mask */
#define UT_GTZC_BLOCK_A                      ( 3u )
#define UT_GTZC_BLOCK_A_MASK                 ( 1u << UT_GTZC_BLOCK_A )

/** Blocks around the border of the first and the second super-block (the SRAM must have more than 32 blocks) */
#define UT_GTZC_BLOCK_BORDER                 ( 30u )
#define UT_GTZC_BLOCK_BORDER_CNT             ( 4u )
#define UT_GTZC_BLOCK_BORDER_MASK_LOW        ( 0xC0000000u )
#define UT_GTZC_BLOCK_BORDER_MASK_HIGH       ( 0x00000003u )

/** A whole super-block of 32 blocks */
#define UT_GTZC_BLOCK_SUPER_CNT              ( 32u )
#define UT_GTZC_ALL_BITS                     ( 0xFFFFFFFFu )

/** Size of the backup SRAM window and its granule */
#define UT_GTZC_BKP_SIZE                     ( BKPSRAM_SIZE )
#define UT_GTZC_BKP_GRANULE                  ( GTZC_REGION_GRANULE_BKPSRAM_BYTE )

/** Count of the granules used by the region tests */
#define UT_GTZC_GRANULE_START                ( 2u )
#define UT_GTZC_GRANULE_CNT                  ( 3u )

/** Maximum count of the callback calls recorded by the tests */
#define UT_GTZC_CB_MAX                       ( 8u )

/** Value which an emulated locked register keeps */
#define UT_GTZC_LOCKED_VALUE                 ( 0u )

/* ============================ LOCAL VARIABLES ============================== */

#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
/** Interrupt handler registered by the module in the Nvic mock */
static nvic_IsrCallback_t utGtzc_IsrHandler = GTZC_NULL_PTR;
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */

/** Sources reported to the illegal access callback */
static gtzc_IllegalSource_t utGtzc_CbSource[ UT_GTZC_CB_MAX ];

/** Count of the calls of the illegal access callback */
static uint32_t utGtzc_CbCnt = 0u;

/* ======================= FORWARD DECLARATIONS ============================= */

static void                UtGtzc_Expect_Start        ( flash_FunctionState_t tzState );
static void                UtGtzc_Init_Plain          ( void );
static void                UtGtzc_Init_Tz             ( void );
static gtzc_RequestState_t UtGtzc_Init_Config         ( const gtzc_Config_t * const config,
                                                        flash_FunctionState_t tzState );
static gtzc_Config_t       UtGtzc_Get_Config          ( void );
static void                UtGtzc_IllegalCallback     ( gtzc_IllegalSource_t source );
static void                UtGtzc_HwModel_PrivLocked  ( void );
static void                UtGtzc_HwModel_SramLocked  ( void );
static void                UtGtzc_HwModel_RegionLocked( void );
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
static nvic_RequestState_t UtGtzc_Nvic_HandlerStub    ( nvic_PeriphIrqList_t irqId,
                                                        const nvic_IsrCallback_t irqHandler,
                                                        int cmockNumCalls );
static void                UtGtzc_HwModel_IerLocked   ( void );
static void                UtGtzc_HwModel_IerKeepsBit ( void );
static void                UtGtzc_HwModel_TzscLockIgnored( void );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */

/* ============================ TEST FIXTURE ================================ */

void setUp( void )
{
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Reset() );

#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    utGtzc_IsrHandler = GTZC_NULL_PTR;
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
    utGtzc_CbCnt      = 0u;

    for( uint32_t idx = 0u; ( UT_GTZC_CB_MAX > idx ); idx++ )
    {
        utGtzc_CbSource[ idx ] = (gtzc_IllegalSource_t)0u;
    }
}


void tearDown( void )
{
    /* No mock to verify beyond the ordered expectations of each test */
}

/* ============================== HELPERS =================================== */

/**
 * \brief Expects the Flash and Rcc calls of the start of \ref Gtzc_Init.
 *
 * \param tzState [in] : TrustZone state reported by the Flash mock.
 */
static void UtGtzc_Expect_Start( flash_FunctionState_t tzState )
{
    /* static: CMock's ReturnThruPtr stores the pointer, not a copy, and dereferences it only
       when the mocked function is actually called (after this helper has returned) */
    static flash_TrustZoneState_t tzRet;

    tzRet.TzState = tzState;

    Flash_Get_TrustZoneState_ExpectAndReturn( GTZC_NULL_PTR, FLASH_REQUEST_OK );
    Flash_Get_TrustZoneState_IgnoreArg_state();
    Flash_Get_TrustZoneState_ReturnThruPtr_state( &tzRet );
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_GTZC1, RCC_REQUEST_OK );
}


/** \brief Initializes the module with the default configuration, the TrustZone is reported disabled. */
static void UtGtzc_Init_Plain( void )
{
    gtzc_Config_t config = UtGtzc_Get_Config();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );
}


/** \brief Initializes the module with the default configuration, the TrustZone is reported enabled. */
static void UtGtzc_Init_Tz( void )
{
    gtzc_Config_t config = UtGtzc_Get_Config();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, UtGtzc_Init_Config( &config, FLASH_FUNCTION_ACTIVE ) );
}


/**
 * \brief Calls \ref Gtzc_Init with the mock expectations of a successful start.
 *
 * \param config  [in] : Configuration.
 * \param tzState [in] : TrustZone state reported by the Flash mock.
 *
 * \return Result of \ref Gtzc_Init.
 */
static gtzc_RequestState_t UtGtzc_Init_Config( const gtzc_Config_t * const config, flash_FunctionState_t tzState )
{
    UtGtzc_Expect_Start( tzState );

    return ( Gtzc_Init( config ) );
}


/** \brief Returns the default configuration of the module. */
static gtzc_Config_t UtGtzc_Get_Config( void )
{
    gtzc_Config_t config;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_DefaultConfig( &config ) );

    return ( config );
}


/** \brief Illegal access callback of the tests, records the sources. */
static void UtGtzc_IllegalCallback( gtzc_IllegalSource_t source )
{
    if( UT_GTZC_CB_MAX > utGtzc_CbCnt )
    {
        utGtzc_CbSource[ utGtzc_CbCnt ] = source;
    }
    else
    {
        /* The record is full, only the count is kept */
    }

    utGtzc_CbCnt++;
}


/** \brief HW model of a locked TZSC: the privilege registers keep their value (writes are ignored). */
static void UtGtzc_HwModel_PrivLocked( void )
{
    GTZC_TZSC1->PRIVCFGR1 = UT_GTZC_LOCKED_VALUE;
    GTZC_TZSC1->PRIVCFGR2 = UT_GTZC_LOCKED_VALUE;
    GTZC_TZSC1->PRIVCFGR3 = UT_GTZC_LOCKED_VALUE;
}


/** \brief HW model of a locked MPCBB2: the privilege registers of the first super-blocks keep their value. */
static void UtGtzc_HwModel_SramLocked( void )
{
    GTZC_MPCBB2->PRIVCFGR[ 0u ] = UT_GTZC_LOCKED_VALUE;
}


/** \brief HW model of a locked watermark subregion of the backup SRAM. */
static void UtGtzc_HwModel_RegionLocked( void )
{
    GTZC_TZSC1->MPCWM4AR     = UT_GTZC_LOCKED_VALUE;
    GTZC_TZSC1->MPCWM4ACFGR  = UT_GTZC_LOCKED_VALUE;
}


#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
/** \brief Nvic mock stub which keeps the interrupt handler registered by the module. */
static nvic_RequestState_t UtGtzc_Nvic_HandlerStub( nvic_PeriphIrqList_t irqId,
                                                    const nvic_IsrCallback_t irqHandler,
                                                    int cmockNumCalls )
{
    (void)irqId;
    (void)cmockNumCalls;

    utGtzc_IsrHandler = irqHandler;

    return ( NVIC_REQUEST_OK );
}


/** \brief HW model of an interrupt enable register which does not take the value. */
static void UtGtzc_HwModel_IerLocked( void )
{
    GTZC_TZIC1->IER3 = UT_GTZC_LOCKED_VALUE;
}


/** \brief HW model of an interrupt enable register which keeps the bit of the RNG source set. */
static void UtGtzc_HwModel_IerKeepsBit( void )
{
    GTZC_TZIC1->IER3 |= GTZC_CFGR3_RNG_Msk;
}


/** \brief HW model of a TZSC control register which does not take the lock bit. */
static void UtGtzc_HwModel_TzscLockIgnored( void )
{
    GTZC_TZSC1->CR = UT_GTZC_LOCKED_VALUE;
}
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */

/* ========================== MODULE MANAGEMENT ============================== */

/**
 * \brief   Gtzc_Get_ModuleVersion() returns the version of the module.
 *
 * \par Expected results
 * - Version is 1.0.0.
 */
void Ut_Gtzc_Get_ModuleVersion_Call_ReturnsVersion( void )
{
    gtzc_ModuleVersion_t version = Gtzc_Get_ModuleVersion();

    TEST_ASSERT_EQUAL_UINT8( 1u, version.Major );
    TEST_ASSERT_EQUAL_UINT8( 0u, version.Minor );
    TEST_ASSERT_EQUAL_UINT8( 0u, version.Patch );
}


/**
 * \brief   Gtzc_Get_DefaultConfig() rejects a null pointer.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Get_DefaultConfig_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_DefaultConfig( GTZC_NULL_PTR ) );
}


/**
 * \brief   Gtzc_Get_DefaultConfig() fills a safe configuration.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned.
 * - Every list is empty, no lock, no callback, interrupt priority 0.
 */
void Ut_Gtzc_Get_DefaultConfig_Call_FillsSafeDefaults( void )
{
    gtzc_Config_t config;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_DefaultConfig( &config ) );

    TEST_ASSERT_NULL( config.PeriphList );
    TEST_ASSERT_EQUAL_UINT32( 0u, config.PeriphListCnt );
    TEST_ASSERT_NULL( config.SramList );
    TEST_ASSERT_EQUAL_UINT32( 0u, config.SramListCnt );
    TEST_ASSERT_NULL( config.RegionList );
    TEST_ASSERT_EQUAL_UINT32( 0u, config.RegionListCnt );
    TEST_ASSERT_NULL( config.IllegalAccessList );
    TEST_ASSERT_EQUAL_UINT32( 0u, config.IllegalAccessListCnt );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, config.ConfigLock );
    TEST_ASSERT_NULL( config.IllegalAccessCallback );
    TEST_ASSERT_EQUAL_UINT32( 0u, config.IrqPriority );
}


/**
 * \brief   Gtzc_Init() rejects a null pointer.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module is called.
 */
void Ut_Gtzc_Init_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( GTZC_NULL_PTR ) );
}


/**
 * \brief   Gtzc_Init() with the default configuration reads the TrustZone state and enables the clock.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the Flash and Rcc mocks were called in this order.
 * - The module is initialized (an attribute can be read) and no register was written.
 */
void Ut_Gtzc_Init_DefaultConfig_EnablesClockAndInitializes( void )
{
    gtzc_Attribute_t attribute;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_NON_SECURE, attribute.Security );
    TEST_ASSERT_EQUAL( GTZC_UNPRIVILEGED, attribute.Privilege );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Init() fails when the Flash module can not tell the TrustZone state.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned, the clock is not enabled (no Rcc call).
 * - The module is not initialized.
 */
void Ut_Gtzc_Init_FlashStateError_ReturnsErrorAndStaysUninitialized( void )
{
    gtzc_Config_t    config = UtGtzc_Get_Config();
    gtzc_Attribute_t attribute;

    Flash_Get_TrustZoneState_ExpectAndReturn( GTZC_NULL_PTR, FLASH_REQUEST_ERROR );
    Flash_Get_TrustZoneState_IgnoreArg_state();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
}


/**
 * \brief   Gtzc_Init() fails when the clock can not be enabled.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and the module is not initialized.
 */
void Ut_Gtzc_Init_RccError_ReturnsErrorAndStaysUninitialized( void )
{
    static flash_TrustZoneState_t tzRet;
    gtzc_Config_t                 config = UtGtzc_Get_Config();
    gtzc_Attribute_t              attribute;

    tzRet.TzState = FLASH_FUNCTION_INACTIVE;

    Flash_Get_TrustZoneState_ExpectAndReturn( GTZC_NULL_PTR, FLASH_REQUEST_OK );
    Flash_Get_TrustZoneState_IgnoreArg_state();
    Flash_Get_TrustZoneState_ReturnThruPtr_state( &tzRet );
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_GTZC1, RCC_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
}


/**
 * \brief   Gtzc_Init() of an initialized module is rejected.
 *
 * \par Expected results
 * - The second call returns GTZC_REQUEST_ERROR without any module call and the module stays initialized.
 */
void Ut_Gtzc_Init_AlreadyInitialized_ReturnsError( void )
{
    gtzc_Config_t    config = UtGtzc_Get_Config();
    gtzc_Attribute_t attribute;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
}


/**
 * \brief   Gtzc_Init() rejects an invalid lock request before any module is called.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Init_InvalidLockRequest_ReturnsErrorWithoutAnyCall( void )
{
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.ConfigLock = (gtzc_FunctionState_t)UT_GTZC_INVALID_VALUE;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
}


/**
 * \brief   Gtzc_Init() rejects a peripheral table without a pointer.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Init_PeriphListWithoutPointer_ReturnsError( void )
{
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.PeriphListCnt = 1u;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
}


/**
 * \brief   Gtzc_Init() rejects an SRAM table without a pointer.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Init_SramListWithoutPointer_ReturnsError( void )
{
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.SramListCnt = 1u;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
}


/**
 * \brief   Gtzc_Init() rejects a region table without a pointer.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Init_RegionListWithoutPointer_ReturnsError( void )
{
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.RegionListCnt = 1u;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
}


/**
 * \brief   Gtzc_Init() rejects an illegal access table without a pointer.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Init_IllegalAccessListWithoutPointer_ReturnsError( void )
{
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.IllegalAccessListCnt = 1u;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
}


/**
 * \brief   Gtzc_Init() rejects an invalid peripheral in the table before any register is written.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned, no module call happened and no register was written.
 */
void Ut_Gtzc_Init_InvalidPeriphInList_ReturnsErrorAndWritesNothing( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED },
        { GTZC_PERIPH_CNT  , GTZC_NON_SECURE, GTZC_PRIVILEGED }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.PeriphList    = list;
    config.PeriphListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Init() rejects an invalid security attribute in the table before any register is written.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned, no module call happened and no register was written.
 */
void Ut_Gtzc_Init_InvalidSecurityInList_ReturnsErrorAndWritesNothing( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, (gtzc_Security_t)UT_GTZC_INVALID_VALUE, GTZC_PRIVILEGED }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.PeriphList    = list;
    config.PeriphListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Init() rejects an invalid privilege attribute in the table before any register is written.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned, no module call happened and no register was written.
 */
void Ut_Gtzc_Init_InvalidPrivilegeInList_ReturnsErrorAndWritesNothing( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, (gtzc_Privilege_t)UT_GTZC_INVALID_VALUE }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.PeriphList    = list;
    config.PeriphListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Init() applies a table of nonsecure peripherals (privilege attribute).
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned.
 * - The privilege bits of the privileged peripherals of the three register groups are set, the bit of the
 *   unprivileged one is clear.
 */
void Ut_Gtzc_Init_PeriphListNonSecure_WritesPrivilegeBits( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED   },
        { UT_GTZC_PERIPH_G2, GTZC_NON_SECURE, GTZC_UNPRIVILEGED },
        { UT_GTZC_PERIPH_G3, GTZC_NON_SECURE, GTZC_PRIVILEGED   }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.PeriphList    = list;
    config.PeriphListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G1, GTZC_TZSC1->PRIVCFGR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR2 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G3, GTZC_TZSC1->PRIVCFGR3 );
}


/**
 * \brief   Gtzc_Init() rejects a secure peripheral when the secure access is not available.
 *
 * \details The TrustZone is reported disabled, so neither the nonsecure state nor the secure state build
 *          has the secure access. The request is checked after the clock is enabled and before the
 *          first register is written.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register was written (also not the privilege bit of the
 *   preceding item).
 * - The module is not initialized afterwards.
 */
void Ut_Gtzc_Init_PeriphListSecureWithoutSecureAccess_ReturnsErrorAndWritesNothing( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED },
        { UT_GTZC_PERIPH_G2, GTZC_SECURE    , GTZC_PRIVILEGED }
    };
    gtzc_Config_t    config = UtGtzc_Get_Config();
    gtzc_Attribute_t attribute;

    config.PeriphList    = list;
    config.PeriphListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR2 );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
}


/**
 * \brief   Gtzc_Init() applies secure peripherals with the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the security and privilege bits of the peripheral are set.
 */
void Ut_Gtzc_Init_PeriphListSecureWithSecureAccess_WritesSecurityAndPrivilegeBits( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G2, GTZC_SECURE, GTZC_PRIVILEGED }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.PeriphList    = list;
    config.PeriphListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, UtGtzc_Init_Config( &config, FLASH_FUNCTION_ACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G2, GTZC_TZSC1->SECCFGR2 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G2, GTZC_TZSC1->PRIVCFGR2 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Init() deinitializes the module when an item can not be applied (locked configuration).
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (the privilege register keeps its value, the read-back differs).
 * - The module is not initialized afterwards.
 */
void Ut_Gtzc_Init_LockedPeriphConfiguration_ReturnsErrorAndDeinitializes( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED }
    };
    gtzc_Config_t    config = UtGtzc_Get_Config();
    gtzc_Attribute_t attribute;

    config.PeriphList    = list;
    config.PeriphListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_PrivLocked ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
}


/**
 * \brief   Gtzc_Init() locks the configuration on request with the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the lock bit of the TZSC is set.
 */
void Ut_Gtzc_Init_LockRequestWithSecureAccess_LocksTzsc( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.ConfigLock = GTZC_FUNCTION_ACTIVE;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, UtGtzc_Init_Config( &config, FLASH_FUNCTION_ACTIVE ) );
    TEST_ASSERT_EQUAL_HEX32( GTZC_TZSC_CR_LCK_Msk, GTZC_TZSC1->CR & GTZC_TZSC_CR_LCK_Msk );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Init() with a lock request fails without the secure access and deinitializes the module.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (the TrustZone is reported disabled) and the module is not initialized.
 */
void Ut_Gtzc_Init_LockRequestWithoutSecureAccess_ReturnsErrorAndDeinitializes( void )
{
#if defined(GTZC_TZIC1)
    gtzc_Config_t    config = UtGtzc_Get_Config();
    gtzc_Attribute_t attribute;

    config.ConfigLock = GTZC_FUNCTION_ACTIVE;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
#else
    TEST_IGNORE_MESSAGE( "The privilege controller needs no secure access" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Deinit() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Deinit_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Deinit() );
}


/**
 * \brief   Gtzc_Deinit() keeps the attributes and the clock and uninitializes the module.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and no Rcc call happens (the clock stays enabled).
 * - The privilege bit stays set, the module is not initialized afterwards.
 */
void Ut_Gtzc_Deinit_Initialized_KeepsAttributesAndUninitializes( void )
{
    gtzc_Attribute_t attribute;

    UtGtzc_Init_Plain();
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G3, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Deinit() );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G3, GTZC_TZSC1->PRIVCFGR3 );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G3, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Deinit() );
}


/**
 * \brief   Gtzc_Deinit() disables every illegal access report with the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the four interrupt enable registers are cleared.
 */
void Ut_Gtzc_Deinit_SecureAccess_DisablesIllegalAccessReports( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();
    GTZC_TZIC1->IER1 = UT_GTZC_ALL_BITS;
    GTZC_TZIC1->IER2 = UT_GTZC_ALL_BITS;
    GTZC_TZIC1->IER3 = UT_GTZC_ALL_BITS;
    GTZC_TZIC1->IER4 = UT_GTZC_ALL_BITS;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Deinit() );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER2 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER3 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER4 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}

/* ======================== PERIPHERAL ATTRIBUTES ============================ */

/**
 * \brief   Gtzc_Get_PeriphAttribute() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Get_PeriphAttribute_NotInitialized_ReturnsError( void )
{
    gtzc_Attribute_t attribute;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
}


/**
 * \brief   Gtzc_Get_PeriphAttribute() rejects a null pointer.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Get_PeriphAttribute_NullPtr_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, GTZC_NULL_PTR ) );
}


/**
 * \brief   Gtzc_Get_PeriphAttribute() rejects an invalid peripheral.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and the attribute is not touched.
 */
void Ut_Gtzc_Get_PeriphAttribute_InvalidPeriph_ReturnsError( void )
{
    gtzc_Attribute_t attribute;

    attribute.Security  = GTZC_SECURE;
    attribute.Privilege = GTZC_PRIVILEGED;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( GTZC_PERIPH_CNT, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_SECURE, attribute.Security );
    TEST_ASSERT_EQUAL( GTZC_PRIVILEGED, attribute.Privilege );
}


/**
 * \brief   Gtzc_Get_PeriphAttribute() reads the privilege bit of the right register group.
 *
 * \par Expected results
 * - The peripheral of the second group is privileged and nonsecure, the peripherals of the other groups
 *   are unprivileged.
 */
void Ut_Gtzc_Get_PeriphAttribute_PrivilegeBitSet_ReturnsPrivileged( void )
{
    gtzc_Attribute_t attribute;

    GTZC_TZSC1->PRIVCFGR2 = UT_GTZC_MASK_G2;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G2, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_NON_SECURE, attribute.Security );
    TEST_ASSERT_EQUAL( GTZC_PRIVILEGED, attribute.Privilege );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_UNPRIVILEGED, attribute.Privilege );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G3, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_UNPRIVILEGED, attribute.Privilege );
}


/**
 * \brief   Gtzc_Get_PeriphAttribute() reads the security bit (works without the secure access).
 *
 * \par Expected results
 * - A secure unprivileged and a secure privileged peripheral are reported as they are set.
 */
void Ut_Gtzc_Get_PeriphAttribute_SecurityBitSet_ReturnsSecure( void )
{
#if defined(GTZC_TZIC1)
    gtzc_Attribute_t attribute;

    GTZC_TZSC1->SECCFGR3  = ( UT_GTZC_MASK_G3 | GTZC_CFGR3_CRC_Msk );
    GTZC_TZSC1->PRIVCFGR3 = UT_GTZC_MASK_G3;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G3, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_SECURE, attribute.Security );
    TEST_ASSERT_EQUAL( GTZC_PRIVILEGED, attribute.Privilege );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( GTZC_PERIPH_CRC, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_SECURE, attribute.Security );
    TEST_ASSERT_EQUAL( GTZC_UNPRIVILEGED, attribute.Privilege );
#else
    TEST_IGNORE_MESSAGE( "The line has no security attribute (privilege controller)" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_PeriphAttribute_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() rejects an invalid peripheral.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_PeriphAttribute_InvalidPeriph_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttribute( GTZC_PERIPH_CNT, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR2 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR3 );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() rejects an invalid security attribute.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_PeriphAttribute_InvalidSecurity_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G1,
                                                 (gtzc_Security_t)UT_GTZC_INVALID_VALUE,
                                                 GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() rejects an invalid privilege attribute.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_PeriphAttribute_InvalidPrivilege_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G1,
                                                 GTZC_NON_SECURE,
                                                 (gtzc_Privilege_t)UT_GTZC_INVALID_VALUE ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() sets the privilege bit of a nonsecure peripheral (any state).
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, only the bit of the peripheral is set in the register of its group.
 */
void Ut_Gtzc_Set_PeriphAttribute_NonSecurePrivileged_SetsPrivilegeBit( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G3, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR2 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G3, GTZC_TZSC1->PRIVCFGR3 );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() clears the privilege bit and keeps the other bits.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, only the bit of the peripheral is cleared.
 */
void Ut_Gtzc_Set_PeriphAttribute_Unprivileged_ClearsPrivilegeBitOnly( void )
{
    GTZC_TZSC1->PRIVCFGR1 = UT_GTZC_ALL_BITS;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_UNPRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( ( UT_GTZC_ALL_BITS & ~UT_GTZC_MASK_G1 ), GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() rejects a secure request without the secure access.
 *
 * \details The TrustZone is reported disabled, so no state has the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written (the privilege bit stays clear).
 */
void Ut_Gtzc_Set_PeriphAttribute_SecureRequestWithoutSecureAccess_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G1, GTZC_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() rejects the nonsecure request for a secure peripheral without the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_PeriphAttribute_NonSecureRequestForSecurePeriph_ReturnsError( void )
{
#if defined(GTZC_TZIC1)
    GTZC_TZSC1->SECCFGR1 = UT_GTZC_MASK_G1;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G1, GTZC_TZSC1->SECCFGR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
#else
    TEST_IGNORE_MESSAGE( "The line has no security attribute (privilege controller)" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() sets the security and the privilege bit with the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, both bits of the peripheral are set.
 */
void Ut_Gtzc_Set_PeriphAttribute_SecureAccess_SetsSecurityAndPrivilegeBits( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G2, GTZC_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G2, GTZC_TZSC1->SECCFGR2 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G2, GTZC_TZSC1->PRIVCFGR2 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() clears the security and the privilege bit with the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, both bits of the peripheral are cleared and the other bits are kept.
 */
void Ut_Gtzc_Set_PeriphAttribute_SecureAccessNonSecureUnprivileged_ClearsBothBits( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    GTZC_TZSC1->SECCFGR1  = UT_GTZC_ALL_BITS;
    GTZC_TZSC1->PRIVCFGR1 = UT_GTZC_ALL_BITS;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_UNPRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( ( UT_GTZC_ALL_BITS & ~UT_GTZC_MASK_G1 ), GTZC_TZSC1->SECCFGR1 );
    TEST_ASSERT_EQUAL_HEX32( ( UT_GTZC_ALL_BITS & ~UT_GTZC_MASK_G1 ), GTZC_TZSC1->PRIVCFGR1 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() reports a locked configuration (writes ignored) as an error.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned because the read-back of the privilege bit differs.
 */
void Ut_Gtzc_Set_PeriphAttribute_LockedConfiguration_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_PrivLocked ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttribute( UT_GTZC_PERIPH_G3, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );
}


/**
 * \brief   Gtzc_Set_PeriphAttributeList() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Set_PeriphAttributeList_NotInitialized_ReturnsError( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED }
    };

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_PeriphAttributeList( list, 1u ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Set_PeriphAttributeList() rejects a null pointer and an empty table.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned in both cases.
 */
void Ut_Gtzc_Set_PeriphAttributeList_NullPtrOrEmpty_ReturnsError( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED }
    };

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_PeriphAttributeList( GTZC_NULL_PTR, 1u ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_PeriphAttributeList( list, 0u ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Set_PeriphAttributeList() checks every item before the first register is written.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned for a table with a valid and an invalid item and nothing is written.
 */
void Ut_Gtzc_Set_PeriphAttributeList_InvalidItem_ReturnsErrorAndWritesNothing( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED },
        { GTZC_PERIPH_CNT  , GTZC_NON_SECURE, GTZC_PRIVILEGED }
    };

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttributeList( list, sizeof( list ) / sizeof( list[ 0u ] ) ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
}


/**
 * \brief   Gtzc_Set_PeriphAttributeList() rejects a secure item without the secure access before it writes.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and the first (valid) item is not written either.
 */
void Ut_Gtzc_Set_PeriphAttributeList_SecureItemWithoutSecureAccess_ReturnsErrorAndWritesNothing( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED },
        { UT_GTZC_PERIPH_G2, GTZC_SECURE    , GTZC_PRIVILEGED }
    };

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttributeList( list, sizeof( list ) / sizeof( list[ 0u ] ) ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR2 );
}


/**
 * \brief   Gtzc_Set_PeriphAttributeList() applies every item of the table.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the privilege bits of the three groups are as requested.
 */
void Ut_Gtzc_Set_PeriphAttributeList_ValidTable_WritesEveryItem( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED   },
        { UT_GTZC_PERIPH_G2, GTZC_NON_SECURE, GTZC_PRIVILEGED   },
        { UT_GTZC_PERIPH_G3, GTZC_NON_SECURE, GTZC_UNPRIVILEGED }
    };

    GTZC_TZSC1->PRIVCFGR3 = UT_GTZC_MASK_G3;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttributeList( list, sizeof( list ) / sizeof( list[ 0u ] ) ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G1, GTZC_TZSC1->PRIVCFGR1 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G2, GTZC_TZSC1->PRIVCFGR2 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->PRIVCFGR3 );
}


/**
 * \brief   Gtzc_Set_PeriphAttributeList() stops with an error when an item is locked.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (read-back of the first item differs).
 */
void Ut_Gtzc_Set_PeriphAttributeList_LockedConfiguration_ReturnsError( void )
{
    const gtzc_PeriphAttribute_t list[] =
    {
        { UT_GTZC_PERIPH_G1, GTZC_NON_SECURE, GTZC_PRIVILEGED }
    };

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_PrivLocked ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_PeriphAttributeList( list, 1u ) );
}


/**
 * \brief   Gtzc_Set_MasterAttribute() has no meaning on the STM32H5 and always fails.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned for an initialized and a not initialized module.
 */
void Ut_Gtzc_Set_MasterAttribute_Call_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_MasterAttribute( GTZC_MASTER_CNT, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_MasterAttribute( GTZC_MASTER_CNT, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );
}

/* =============================== SRAM BLOCKS =============================== */

/** Offset of a range start which is not block aligned, size of a range of three blocks and the resulting blocks */
#define UT_GTZC_ROUND_OFFSET                 ( GTZC_SRAM_BLOCK_SIZE_BYTE + 1u )
#define UT_GTZC_ROUND_SIZE                   ( 3u * GTZC_SRAM_BLOCK_SIZE_BYTE )
#define UT_GTZC_ROUND_MASK                   ( 0x0000000Cu )

/** Size of a range which holds no complete block when it starts one byte after the start of the SRAM */
#define UT_GTZC_EMPTY_SIZE                   ( GTZC_SRAM_BLOCK_SIZE_BYTE - 1u )

/** Size of the range of two blocks and the blocks 2 and 3 */
#define UT_GTZC_TWO_BLOCKS                   ( 2u * GTZC_SRAM_BLOCK_SIZE_BYTE )
#define UT_GTZC_FIRST_OF_TWO                 ( 2u )

/** Mask of block 33 in the privilege register of the second super-block */
#define UT_GTZC_SECOND_SUPER_MASK            ( 2u )

/** Offset and size of the range around the border of the first and the second super-block */
#define UT_GTZC_BORDER_OFFSET                ( UT_GTZC_BLOCK_BORDER * GTZC_SRAM_BLOCK_SIZE_BYTE )
#define UT_GTZC_BORDER_SIZE                  ( UT_GTZC_BLOCK_BORDER_CNT * GTZC_SRAM_BLOCK_SIZE_BYTE )

/** Lock bit of the second super-block */
#define UT_GTZC_LOCK_SUPER1                  ( 2u )

/**
 * \brief   Gtzc_Get_SramBlockAttribute() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Get_SramBlockAttribute_NotInitialized_ReturnsError( void )
{
    gtzc_Attribute_t attribute;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_SramBlockAttribute( GTZC_SRAM_2, 0u, &attribute ) );
}


/**
 * \brief   Gtzc_Get_SramBlockAttribute() rejects a null pointer, an invalid SRAM and an invalid block.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned in every case.
 */
void Ut_Gtzc_Get_SramBlockAttribute_InvalidParameter_ReturnsError( void )
{
    gtzc_Attribute_t attribute;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_SramBlockAttribute( GTZC_SRAM_2, 0u, GTZC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_SramBlockAttribute( GTZC_SRAM_CNT, 0u, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Get_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_SRAM2_BLOCKS, &attribute ) );
}


/**
 * \brief   Gtzc_Get_SramBlockAttribute() reads the privilege bit of the block.
 *
 * \par Expected results
 * - The block with the preset bit is privileged, the neighbour block is unprivileged, both are nonsecure.
 */
void Ut_Gtzc_Get_SramBlockAttribute_PrivilegeBitSet_ReturnsPrivileged( void )
{
    gtzc_Attribute_t attribute;

    GTZC_MPCBB2->PRIVCFGR[ 0u ] = UT_GTZC_BLOCK_A_MASK;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_NON_SECURE, attribute.Security );
    TEST_ASSERT_EQUAL( GTZC_PRIVILEGED, attribute.Privilege );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Get_SramBlockAttribute( GTZC_SRAM_2, ( UT_GTZC_BLOCK_A + 1u ), &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_UNPRIVILEGED, attribute.Privilege );
}


/**
 * \brief   Gtzc_Get_SramBlockAttribute() reads the security bit (works without the secure access).
 *
 * \par Expected results
 * - The block with the preset security bit is secure.
 */
void Ut_Gtzc_Get_SramBlockAttribute_SecurityBitSet_ReturnsSecure( void )
{
#if defined(GTZC_TZIC1)
    gtzc_Attribute_t attribute;

    GTZC_MPCBB2->SECCFGR[ 0u ] = UT_GTZC_BLOCK_A_MASK;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_SECURE, attribute.Security );
    TEST_ASSERT_EQUAL( GTZC_UNPRIVILEGED, attribute.Privilege );
#else
    TEST_IGNORE_MESSAGE( "The line has no security attribute (privilege controller)" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramBlockAttribute_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() rejects an invalid SRAM, block, security and privilege attribute.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned in every case and no register is written.
 */
void Ut_Gtzc_Set_SramBlockAttribute_InvalidParameter_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_CNT, 0u, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2,
                                                    UT_GTZC_SRAM2_BLOCKS,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2,
                                                    0u,
                                                    (gtzc_Security_t)UT_GTZC_INVALID_VALUE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2,
                                                    0u,
                                                    GTZC_NON_SECURE,
                                                    (gtzc_Privilege_t)UT_GTZC_INVALID_VALUE ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() sets the privilege bit of one block of the SRAM2 (any state).
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, only the bit of the block is set in the register of the MPCBB2.
 */
void Ut_Gtzc_Set_SramBlockAttribute_NonSecurePrivileged_SetsPrivilegeBit( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_BLOCK_A_MASK, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB1->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() addresses the MPCBB of the SRAM1.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the bit is set in the register of the MPCBB1 and not in the MPCBB2.
 */
void Ut_Gtzc_Set_SramBlockAttribute_Sram1_WritesMpcbb1( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_1, UT_GTZC_BLOCK_A, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_BLOCK_A_MASK, GTZC_MPCBB1->PRIVCFGR[ 0u ] );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() clears the privilege bit and keeps the other bits.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, only the bit of the block is cleared.
 */
void Ut_Gtzc_Set_SramBlockAttribute_Unprivileged_ClearsPrivilegeBitOnly( void )
{
    GTZC_MPCBB2->PRIVCFGR[ 0u ] = UT_GTZC_ALL_BITS;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2,
                                                    UT_GTZC_BLOCK_A,
                                                    GTZC_NON_SECURE,
                                                    GTZC_UNPRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( ( UT_GTZC_ALL_BITS & ~UT_GTZC_BLOCK_A_MASK ), GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() writes the block of the second super-block to the second register.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, bit 1 of PRIVCFGR[ 1 ] is set (block 33). Ignored when the SRAM2 has one
 *   super-block only.
 */
void Ut_Gtzc_Set_SramBlockAttribute_SecondSuperBlock_WritesSecondRegister( void )
{
    UtGtzc_Init_Plain();

    if( UT_GTZC_SRAM2_BLOCKS > UT_GTZC_BLOCK_SUPER_CNT )
    {
        TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                           Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2,
                                                        ( UT_GTZC_BLOCK_SUPER_CNT + 1u ),
                                                        GTZC_NON_SECURE,
                                                        GTZC_PRIVILEGED ) );

        TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
        TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SECOND_SUPER_MASK, GTZC_MPCBB2->PRIVCFGR[ 1u ] );
    }
    else
    {
        TEST_IGNORE_MESSAGE( "The SRAM2 of the line has one super-block only" );
    }
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() rejects a secure request without the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramBlockAttribute_SecureRequestWithoutSecureAccess_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, GTZC_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() rejects the nonsecure request for a secure block without the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramBlockAttribute_NonSecureRequestForSecureBlock_ReturnsError( void )
{
#if defined(GTZC_TZIC1)
    GTZC_MPCBB2->SECCFGR[ 0u ] = UT_GTZC_BLOCK_A_MASK;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_BLOCK_A_MASK, GTZC_MPCBB2->SECCFGR[ 0u ] );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
#else
    TEST_IGNORE_MESSAGE( "The line has no security attribute (privilege controller)" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() sets the security and the privilege bit with the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, both bits of the block are set.
 */
void Ut_Gtzc_Set_SramBlockAttribute_SecureAccess_SetsSecurityAndPrivilegeBits( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, GTZC_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_BLOCK_A_MASK, GTZC_MPCBB2->SECCFGR[ 0u ] );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_BLOCK_A_MASK, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() rejects a block of a locked super-block.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramBlockAttribute_LockedSuperBlock_ReturnsError( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    GTZC_MPCBB2->CFGLOCKR1 = 1u;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, GTZC_SECURE, GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->SECCFGR[ 0u ] );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_SramBlockAttribute() reports a locked configuration (writes ignored) as an error.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned because the read-back of the privilege register differs.
 */
void Ut_Gtzc_Set_SramBlockAttribute_WriteIgnored_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_SramLocked ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramBlockAttribute( GTZC_SRAM_2, UT_GTZC_BLOCK_A, GTZC_NON_SECURE, GTZC_PRIVILEGED ) );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramRangeAttribute_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    SRAM2_BASE_NS,
                                                    GTZC_SRAM_BLOCK_SIZE_BYTE,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() rejects an invalid SRAM, security and privilege attribute.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned in every case and no register is written.
 */
void Ut_Gtzc_Set_SramRangeAttribute_InvalidParameter_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_CNT,
                                                    SRAM2_BASE_NS,
                                                    GTZC_SRAM_BLOCK_SIZE_BYTE,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    SRAM2_BASE_NS,
                                                    GTZC_SRAM_BLOCK_SIZE_BYTE,
                                                    (gtzc_Security_t)UT_GTZC_INVALID_VALUE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    SRAM2_BASE_NS,
                                                    GTZC_SRAM_BLOCK_SIZE_BYTE,
                                                    GTZC_NON_SECURE,
                                                    (gtzc_Privilege_t)UT_GTZC_INVALID_VALUE ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() rejects an empty range.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramRangeAttribute_ZeroSize_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    SRAM2_BASE_NS,
                                                    0u,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() rejects a start address outside of the SRAM.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned for an address below and an address behind the SRAM, nothing is written.
 */
void Ut_Gtzc_Set_SramRangeAttribute_StartOutsideSram_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    ( SRAM2_BASE_NS - 1u ),
                                                    GTZC_SRAM_BLOCK_SIZE_BYTE,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    ( SRAM2_BASE_NS + SRAM2_SIZE ),
                                                    GTZC_SRAM_BLOCK_SIZE_BYTE,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() rejects a range which ends behind the SRAM.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramRangeAttribute_RangeExceedsSram_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    SRAM2_BASE_NS,
                                                    ( SRAM2_SIZE + GTZC_SRAM_BLOCK_SIZE_BYTE ),
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() rounds the range inwards to whole blocks.
 *
 * \details The range starts one byte behind the second block and is three blocks long: only the blocks 2 and 3
 *          lie completely inside.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and exactly the privilege bits of the blocks 2 and 3 are set.
 */
void Ut_Gtzc_Set_SramRangeAttribute_UnalignedRange_RoundsInwards( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    ( SRAM2_BASE_NS + UT_GTZC_ROUND_OFFSET ),
                                                    UT_GTZC_ROUND_SIZE,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_ROUND_MASK, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() rejects a range which holds no complete block.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramRangeAttribute_EmptyAfterRounding_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    ( SRAM2_BASE_NS + 1u ),
                                                    UT_GTZC_EMPTY_SIZE,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() accepts the address in the secure alias.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the privilege bits of the blocks 2 and 3 are set.
 */
void Ut_Gtzc_Set_SramRangeAttribute_SecureAliasAddress_IsAccepted( void )
{
#if defined(GTZC_TZIC1)
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    ( SRAM2_BASE_S + UT_GTZC_TWO_BLOCKS ),
                                                    UT_GTZC_TWO_BLOCKS,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_ROUND_MASK, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
#else
    TEST_IGNORE_MESSAGE( "The line has no secure alias of the SRAM (privilege controller)" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() sets a whole super-block with one register write.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the privilege register of the first super-block has all bits set.
 */
void Ut_Gtzc_Set_SramRangeAttribute_WholeSuperBlock_SetsAllBits( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    SRAM2_BASE_NS,
                                                    ( UT_GTZC_BLOCK_SUPER_CNT * GTZC_SRAM_BLOCK_SIZE_BYTE ),
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_ALL_BITS, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() splits a range at the border of two super-blocks.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the blocks 30 and 31 are set in the first and the blocks 32 and 33 in the
 *   second register. Ignored when the SRAM2 has one super-block only.
 */
void Ut_Gtzc_Set_SramRangeAttribute_RangeAcrossSuperBlocks_WritesBothRegisters( void )
{
    UtGtzc_Init_Plain();

    if( UT_GTZC_SRAM2_BLOCKS > ( UT_GTZC_BLOCK_BORDER + UT_GTZC_BLOCK_BORDER_CNT ) )
    {
        TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                           Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                        ( SRAM2_BASE_NS + UT_GTZC_BORDER_OFFSET ),
                                                        UT_GTZC_BORDER_SIZE,
                                                        GTZC_NON_SECURE,
                                                        GTZC_PRIVILEGED ) );

        TEST_ASSERT_EQUAL_HEX32( UT_GTZC_BLOCK_BORDER_MASK_LOW, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
        TEST_ASSERT_EQUAL_HEX32( UT_GTZC_BLOCK_BORDER_MASK_HIGH, GTZC_MPCBB2->PRIVCFGR[ 1u ] );
    }
    else
    {
        TEST_IGNORE_MESSAGE( "The SRAM2 of the line has one super-block only" );
    }
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() rejects a secure request without the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_SramRangeAttribute_SecureRequestWithoutSecureAccess_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    SRAM2_BASE_NS,
                                                    UT_GTZC_TWO_BLOCKS,
                                                    GTZC_SECURE,
                                                    GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() sets the security and the privilege bits with the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the blocks 2 and 3 are secure and privileged.
 */
void Ut_Gtzc_Set_SramRangeAttribute_SecureAccess_SetsSecurityAndPrivilegeBits( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    ( SRAM2_BASE_S + UT_GTZC_TWO_BLOCKS ),
                                                    UT_GTZC_TWO_BLOCKS,
                                                    GTZC_SECURE,
                                                    GTZC_PRIVILEGED ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_ROUND_MASK, GTZC_MPCBB2->SECCFGR[ 0u ] );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_ROUND_MASK, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() checks every super-block before it writes the first one.
 *
 * \details The second super-block is locked, the range covers the end of the first and the start of the second.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and the first super-block is not written either. Ignored when the SRAM2 has
 *   one super-block only.
 */
void Ut_Gtzc_Set_SramRangeAttribute_SecondSuperBlockLocked_ReturnsErrorAndWritesNothing( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    GTZC_MPCBB2->CFGLOCKR1 = UT_GTZC_LOCK_SUPER1;

    UtGtzc_Init_Tz();

    if( UT_GTZC_SRAM2_BLOCKS > ( UT_GTZC_BLOCK_BORDER + UT_GTZC_BLOCK_BORDER_CNT ) )
    {
        TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                           Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                        ( SRAM2_BASE_S + UT_GTZC_BORDER_OFFSET ),
                                                        UT_GTZC_BORDER_SIZE,
                                                        GTZC_NON_SECURE,
                                                        GTZC_PRIVILEGED ) );

        TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
        TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 1u ] );
    }
    else
    {
        TEST_IGNORE_MESSAGE( "The SRAM2 of the line has one super-block only" );
    }
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_SramRangeAttribute() reports a locked configuration (writes ignored) as an error.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned because the read-back of the privilege register differs.
 */
void Ut_Gtzc_Set_SramRangeAttribute_WriteIgnored_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_SramLocked ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_SramRangeAttribute( GTZC_SRAM_2,
                                                    SRAM2_BASE_NS,
                                                    UT_GTZC_TWO_BLOCKS,
                                                    GTZC_NON_SECURE,
                                                    GTZC_PRIVILEGED ) );
}


/**
 * \brief   Gtzc_Init() applies a table of SRAM ranges (privilege attribute).
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the privilege bits of the blocks 2 and 3 of the SRAM2 are set.
 */
void Ut_Gtzc_Init_SramListNonSecure_WritesPrivilegeBits( void )
{
    const gtzc_SramRange_t list[] =
    {
        { GTZC_SRAM_2, ( SRAM2_BASE_NS + UT_GTZC_TWO_BLOCKS ), UT_GTZC_TWO_BLOCKS, GTZC_NON_SECURE, GTZC_PRIVILEGED }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.SramList    = list;
    config.SramListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_ROUND_MASK, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}


/**
 * \brief   Gtzc_Init() rejects an invalid SRAM item before any register is written.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Init_InvalidSramInList_ReturnsErrorWithoutAnyCall( void )
{
    const gtzc_SramRange_t list[] =
    {
        { GTZC_SRAM_CNT, SRAM2_BASE_NS, UT_GTZC_TWO_BLOCKS, GTZC_NON_SECURE, GTZC_PRIVILEGED }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.SramList    = list;
    config.SramListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
}


/**
 * \brief   Gtzc_Init() rejects a secure SRAM range without the secure access before it writes.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register was written (the TrustZone is reported disabled).
 */
void Ut_Gtzc_Init_SramListSecureWithoutSecureAccess_ReturnsErrorAndWritesNothing( void )
{
    const gtzc_SramRange_t list[] =
    {
        { GTZC_SRAM_2, SRAM2_BASE_NS, UT_GTZC_TWO_BLOCKS, GTZC_SECURE, GTZC_PRIVILEGED }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.SramList    = list;
    config.SramListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_MPCBB2->PRIVCFGR[ 0u ] );
}

/* ============================= WATERMARK REGIONS =========================== */

/** Start and size of a subregion of the backup SRAM: granules 2 to 4 */
#define UT_GTZC_BKP_START                    ( UT_GTZC_GRANULE_START * UT_GTZC_BKP_GRANULE )
#define UT_GTZC_BKP_LENGTH                   ( UT_GTZC_GRANULE_CNT * UT_GTZC_BKP_GRANULE )

/** Value of the range register of a subregion with the given start and length in granules */
#define UT_GTZC_RANGE_REG( start, length )   ( ( (uint32_t)( length ) << GTZC_TZSC_MPCWMR_SUBZ_LENGTH_Pos ) | \
                                               ( (uint32_t)( start  ) << GTZC_TZSC_MPCWMR_SUBZ_START_Pos  ) )

/** Start of a range which is rounded inwards (one byte behind the first granule) and the resulting range */
#define UT_GTZC_BKP_ROUND_START              ( 1u )
#define UT_GTZC_BKP_ROUND_FIRST              ( 1u )
#define UT_GTZC_BKP_ROUND_CNT                ( 2u )

/** Overlap test: the other subregion holds the granules 2 to 4 */
#define UT_GTZC_SIBLING_START                ( 2u )
#define UT_GTZC_SIBLING_CNT                  ( 3u )
#define UT_GTZC_OVERLAP_START                ( 3u )
#define UT_GTZC_OVERLAP_CNT                  ( 2u )
#define UT_GTZC_ADJACENT_START               ( 5u )
#define UT_GTZC_OVERLAP_OFFSET               ( UT_GTZC_OVERLAP_START * GTZC_REGION_GRANULE_EXT_BYTE )
#define UT_GTZC_ADJACENT_OFFSET              ( UT_GTZC_ADJACENT_START * GTZC_REGION_GRANULE_EXT_BYTE )
#define UT_GTZC_OVERLAP_SIZE                 ( UT_GTZC_OVERLAP_CNT * GTZC_REGION_GRANULE_EXT_BYTE )
#define UT_GTZC_EXT_ROUND_SIZE               ( UT_GTZC_GRANULE_CNT * GTZC_REGION_GRANULE_EXT_BYTE )

/**
 * \brief   Returns the configuration of an enabled subregion.
 *
 * \param startAddress [in] : First address of the subregion.
 * \param size         [in] : Size of the subregion in bytes.
 * \param security     [in] : Security attribute.
 * \param privilege    [in] : Privilege attribute.
 *
 * \return Configuration of the subregion.
 */
static gtzc_RegionConfig_t UtGtzc_Get_RegionConfig( gtzc_Address_t startAddress,
                                                    gtzc_Size_t size,
                                                    gtzc_Security_t security,
                                                    gtzc_Privilege_t privilege )
{
    gtzc_RegionConfig_t regionConfig;

    regionConfig.State        = GTZC_FUNCTION_ACTIVE;
    regionConfig.StartAddress = startAddress;
    regionConfig.Size         = size;
    regionConfig.Security     = security;
    regionConfig.Privilege    = privilege;

    return ( regionConfig );
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_WatermarkRegion_NotInitialized_ReturnsError( void )
{
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( BKPSRAM_BASE_NS,
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() rejects an invalid region, a null pointer and invalid items.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned in every case and no register is written.
 */
void Ut_Gtzc_Set_WatermarkRegion_InvalidParameter_ReturnsError( void )
{
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( BKPSRAM_BASE_NS,
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_CNT, &regionConfig ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, GTZC_NULL_PTR ) );

    regionConfig.Security = (gtzc_Security_t)UT_GTZC_INVALID_VALUE;
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    regionConfig.Security  = GTZC_NON_SECURE;
    regionConfig.Privilege = (gtzc_Privilege_t)UT_GTZC_INVALID_VALUE;
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    regionConfig.Privilege = GTZC_PRIVILEGED;
    regionConfig.State     = (gtzc_FunctionState_t)UT_GTZC_INVALID_VALUE;
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4AR );
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() needs the secure access on a line with the TrustZone.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (the TrustZone is reported disabled) and no register is written.
 */
void Ut_Gtzc_Set_WatermarkRegion_WithoutSecureAccess_ReturnsError( void )
{
#if defined(GTZC_TZIC1)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( BKPSRAM_BASE_NS,
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4AR );
#else
    TEST_IGNORE_MESSAGE( "The privilege controller needs no secure access" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() writes the range and enables a privileged subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the range register holds start 2 and length 3 granules, the configuration
 *   register has the enable and the privilege bit.
 */
void Ut_Gtzc_Set_WatermarkRegion_PrivilegedRegion_WritesRangeAndEnables( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( BKPSRAM_BASE_NS + UT_GTZC_BKP_START ),
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_RANGE_REG( UT_GTZC_GRANULE_START, UT_GTZC_GRANULE_CNT ),
                             GTZC_TZSC1->MPCWM4AR );
    TEST_ASSERT_EQUAL_HEX32( ( GTZC_TZSC_MPCWM_CFGR_SREN_Msk | GTZC_TZSC_MPCWM_CFGR_PRIV_Msk ),
                             GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() leaves the privilege bit clear for an unprivileged subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the configuration register has the enable bit only.
 */
void Ut_Gtzc_Set_WatermarkRegion_UnprivilegedRegion_ClearsPrivilegeBit( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( BKPSRAM_BASE_NS + UT_GTZC_BKP_START ),
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_UNPRIVILEGED );

    GTZC_TZSC1->MPCWM4ACFGR = GTZC_TZSC_MPCWM_CFGR_PRIV_Msk;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( GTZC_TZSC_MPCWM_CFGR_SREN_Msk, GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() sets the security bit of a secure subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the configuration register has the enable, the security and the privilege bit.
 */
void Ut_Gtzc_Set_WatermarkRegion_SecureRegion_SetsSecurityBit( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( BKPSRAM_BASE_S + UT_GTZC_BKP_START ),
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( ( GTZC_TZSC_MPCWM_CFGR_SREN_Msk | GTZC_TZSC_MPCWM_CFGR_SEC_Msk |
                               GTZC_TZSC_MPCWM_CFGR_PRIV_Msk ),
                             GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() on the privilege controller rejects a secure subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_WatermarkRegion_SecureRegionOnPrivilegeController_ReturnsError( void )
{
#if !defined(GTZC_TZIC1)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( BKPSRAM_BASE_NS,
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "The line has a security attribute (TrustZone)" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() rounds the range inwards to the granularity.
 *
 * \details The range starts one byte behind the start of the window and is three granules long: only the
 *          granules 1 and 2 lie completely inside.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the range register holds start 1 and length 2 granules.
 */
void Ut_Gtzc_Set_WatermarkRegion_UnalignedRange_RoundsInwards( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( BKPSRAM_BASE_NS + UT_GTZC_BKP_ROUND_START ),
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_RANGE_REG( UT_GTZC_BKP_ROUND_FIRST, UT_GTZC_BKP_ROUND_CNT ),
                             GTZC_TZSC1->MPCWM4AR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() rejects a range without a complete granule.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_WatermarkRegion_EmptyAfterRounding_ReturnsError( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( BKPSRAM_BASE_NS + UT_GTZC_BKP_ROUND_START ),
                                                                ( UT_GTZC_BKP_GRANULE - 1u ),
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4AR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() rejects an empty range and a range outside of the memory window.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned for a zero size, a start below the window, a start behind the window and a
 *   range which ends behind the window; no register is written.
 */
void Ut_Gtzc_Set_WatermarkRegion_RangeOutsideWindow_ReturnsError( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( BKPSRAM_BASE_NS,
                                                                0u,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    regionConfig.StartAddress = ( BKPSRAM_BASE_NS - UT_GTZC_BKP_GRANULE );
    regionConfig.Size         = UT_GTZC_BKP_LENGTH;
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    regionConfig.StartAddress = ( BKPSRAM_BASE_NS + UT_GTZC_BKP_SIZE );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    regionConfig.StartAddress = BKPSRAM_BASE_NS;
    regionConfig.Size         = ( UT_GTZC_BKP_SIZE + UT_GTZC_BKP_GRANULE );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4AR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() disables a subregion and keeps its range.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the enable bit is cleared and the range register is not touched.
 */
void Ut_Gtzc_Set_WatermarkRegion_Disable_ClearsEnableBitAndKeepsRange( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( 0u, 0u, GTZC_NON_SECURE, GTZC_UNPRIVILEGED );

    GTZC_TZSC1->MPCWM4ACFGR = GTZC_TZSC_MPCWM_CFGR_SREN_Msk;
    GTZC_TZSC1->MPCWM4AR    = UT_GTZC_RANGE_REG( UT_GTZC_GRANULE_START, UT_GTZC_GRANULE_CNT );

    UtGtzc_Init_Tz();

    regionConfig.State = GTZC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_RANGE_REG( UT_GTZC_GRANULE_START, UT_GTZC_GRANULE_CNT ),
                             GTZC_TZSC1->MPCWM4AR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() reports a locked subregion (writes ignored) as an error.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned because the read-back of the configuration register differs.
 */
void Ut_Gtzc_Set_WatermarkRegion_WriteIgnored_ReturnsError( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( BKPSRAM_BASE_NS,
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_RegionLocked ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() rounds the range of an external memory to the granularity of 128 Kbytes.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the range register of the subregion A of the OCTOSPI1 holds start 1 and
 *   length 2 granules. Ignored on a line without the OCTOSPI1.
 */
void Ut_Gtzc_Set_WatermarkRegion_ExternalMemory_RoundsToLargeGranule( void )
{
#if defined(OCTOSPI1) && \
    defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( OCTOSPI1_BASE + UT_GTZC_BKP_ROUND_START ),
                                                                UT_GTZC_EXT_ROUND_SIZE,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_OCTOSPI1_A, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_RANGE_REG( UT_GTZC_BKP_ROUND_FIRST, UT_GTZC_BKP_ROUND_CNT ),
                             GTZC_TZSC1->MPCWM1AR );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM1BR );
#else
    TEST_IGNORE_MESSAGE( "Needs the OCTOSPI1 and the secure access (secure state build on a line with the TrustZone)" );
#endif /* OCTOSPI1 && UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() rejects a subregion which overlaps the other subregion of the memory.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and the subregion A is not written. Ignored on a line without the OCTOSPI1.
 */
void Ut_Gtzc_Set_WatermarkRegion_OverlapsEnabledSibling_ReturnsError( void )
{
#if defined(OCTOSPI1) && \
    defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( OCTOSPI1_BASE + UT_GTZC_OVERLAP_OFFSET ),
                                                                UT_GTZC_OVERLAP_SIZE,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    GTZC_TZSC1->MPCWM1BCFGR = GTZC_TZSC_MPCWM_CFGR_SREN_Msk;
    GTZC_TZSC1->MPCWM1BR    = UT_GTZC_RANGE_REG( UT_GTZC_SIBLING_START, UT_GTZC_SIBLING_CNT );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_WatermarkRegion( GTZC_REGION_OCTOSPI1_A, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM1ACFGR );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM1AR );
#else
    TEST_IGNORE_MESSAGE( "Needs the OCTOSPI1 and the secure access (secure state build on a line with the TrustZone)" );
#endif /* OCTOSPI1 && UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() accepts a subregion which only touches the other subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned (the first granule of A is the one behind the last granule of B).
 *   Ignored on a line without the OCTOSPI1.
 */
void Ut_Gtzc_Set_WatermarkRegion_AdjacentToSibling_IsAccepted( void )
{
#if defined(OCTOSPI1) && \
    defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( OCTOSPI1_BASE + UT_GTZC_ADJACENT_OFFSET ),
                                                                UT_GTZC_OVERLAP_SIZE,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    GTZC_TZSC1->MPCWM1BCFGR = GTZC_TZSC_MPCWM_CFGR_SREN_Msk;
    GTZC_TZSC1->MPCWM1BR    = UT_GTZC_RANGE_REG( UT_GTZC_SIBLING_START, UT_GTZC_SIBLING_CNT );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_OCTOSPI1_A, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_RANGE_REG( UT_GTZC_ADJACENT_START, UT_GTZC_OVERLAP_CNT ),
                             GTZC_TZSC1->MPCWM1AR );
#else
    TEST_IGNORE_MESSAGE( "Needs the OCTOSPI1 and the secure access (secure state build on a line with the TrustZone)" );
#endif /* OCTOSPI1 && UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() ignores the range of a disabled sibling.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned for a range which overlaps the range register of the disabled subregion B.
 *   Ignored on a line without the OCTOSPI1.
 */
void Ut_Gtzc_Set_WatermarkRegion_OverlapsDisabledSibling_IsAccepted( void )
{
#if defined(OCTOSPI1) && \
    defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( OCTOSPI1_BASE + UT_GTZC_OVERLAP_OFFSET ),
                                                                UT_GTZC_OVERLAP_SIZE,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    GTZC_TZSC1->MPCWM1BR = UT_GTZC_RANGE_REG( UT_GTZC_SIBLING_START, UT_GTZC_SIBLING_CNT );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_OCTOSPI1_A, &regionConfig ) );
#else
    TEST_IGNORE_MESSAGE( "Needs the OCTOSPI1 and the secure access (secure state build on a line with the TrustZone)" );
#endif /* OCTOSPI1 && UT_GTZC_REGION_WRITABLE */
}


#if defined(UT_GTZC_REGION_WRITABLE)
/** Range register value written by the order test and the value of the old range */
#define UT_GTZC_ORDER_OLD_START              ( 1u )
#define UT_GTZC_ORDER_OLD_CNT                ( 1u )

/** Count of the stores of the new range seen by the HW model */
static volatile uint32_t utGtzc_OrderSeen = 0u;

/** Enable bit of the subregion at the moment the new range was written */
static volatile uint32_t utGtzc_SrenAtRangeWrite = 0u;

/** \brief HW model which records the enable bit of the subregion when the new range lands in the range register. */
static void UtGtzc_HwModel_RegionOrder( void )
{
    if( ( UT_GTZC_RANGE_REG( UT_GTZC_GRANULE_START, UT_GTZC_GRANULE_CNT ) == GTZC_TZSC1->MPCWM4AR ) &&
        ( 0u == utGtzc_OrderSeen )                                                                    )
    {
        utGtzc_OrderSeen        = 1u;
        utGtzc_SrenAtRangeWrite = ( GTZC_TZSC1->MPCWM4ACFGR & GTZC_TZSC_MPCWM_CFGR_SREN_Msk );
    }
    else
    {
        /* The new range was not written yet or it was already recorded, no action required */
    }
}
#endif /* UT_GTZC_REGION_WRITABLE */


/**
 * \brief   Gtzc_Set_WatermarkRegion() disables a running subregion before it rewrites the range.
 *
 * \details A HW model records the enable bit at the moment the new range is stored in the range register.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the enable bit was clear when the range was written.
 */
void Ut_Gtzc_Set_WatermarkRegion_RunningRegion_IsDisabledBeforeRangeWrite( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( BKPSRAM_BASE_NS + UT_GTZC_BKP_START ),
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    GTZC_TZSC1->MPCWM4ACFGR = ( GTZC_TZSC_MPCWM_CFGR_SREN_Msk | GTZC_TZSC_MPCWM_CFGR_PRIV_Msk );
    GTZC_TZSC1->MPCWM4AR    = UT_GTZC_RANGE_REG( UT_GTZC_ORDER_OLD_START, UT_GTZC_ORDER_OLD_CNT );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_RegionOrder ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_UINT32( 1u, utGtzc_OrderSeen );
    TEST_ASSERT_EQUAL_HEX32( 0u, utGtzc_SrenAtRangeWrite );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Set_WatermarkRegion() keeps the lock bit of the subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned (the lock bit is a set-only bit of RegMem plain memory, the write is not ignored) and
 *   the lock bit is still set, the enable and the privilege bit are set.
 */
void Ut_Gtzc_Set_WatermarkRegion_LockBitSet_KeepsLockBit( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig = UtGtzc_Get_RegionConfig( ( BKPSRAM_BASE_NS + UT_GTZC_BKP_START ),
                                                                UT_GTZC_BKP_LENGTH,
                                                                GTZC_NON_SECURE,
                                                                GTZC_PRIVILEGED );

    GTZC_TZSC1->MPCWM4ACFGR = GTZC_TZSC_MPCWM_CFGR_SRLOCK_Msk;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL_HEX32( ( GTZC_TZSC_MPCWM_CFGR_SRLOCK_Msk | GTZC_TZSC_MPCWM_CFGR_SREN_Msk |
                               GTZC_TZSC_MPCWM_CFGR_PRIV_Msk ),
                             GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Get_WatermarkRegion() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Get_WatermarkRegion_NotInitialized_ReturnsError( void )
{
    gtzc_RegionConfig_t regionConfig;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );
}


/**
 * \brief   Gtzc_Get_WatermarkRegion() rejects a null pointer and an invalid region.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned in both cases.
 */
void Ut_Gtzc_Get_WatermarkRegion_InvalidParameter_ReturnsError( void )
{
    gtzc_RegionConfig_t regionConfig;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_WatermarkRegion( GTZC_REGION_BKPSRAM, GTZC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_WatermarkRegion( GTZC_REGION_CNT, &regionConfig ) );
}


/**
 * \brief   Gtzc_Get_WatermarkRegion() needs the secure access on a line with the TrustZone.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (the TrustZone is reported disabled).
 */
void Ut_Gtzc_Get_WatermarkRegion_WithoutSecureAccess_ReturnsError( void )
{
#if defined(GTZC_TZIC1)
    gtzc_RegionConfig_t regionConfig;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );
#else
    TEST_IGNORE_MESSAGE( "The privilege controller needs no secure access" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Get_WatermarkRegion() returns the configuration of an enabled subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the subregion is active with the start address (in the alias of the build),
 *   the size and the privilege attribute of the registers, nonsecure.
 */
void Ut_Gtzc_Get_WatermarkRegion_EnabledRegion_ReturnsConfiguration( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    gtzc_RegionConfig_t regionConfig;

    GTZC_TZSC1->MPCWM4ACFGR = ( GTZC_TZSC_MPCWM_CFGR_SREN_Msk | GTZC_TZSC_MPCWM_CFGR_PRIV_Msk );
    GTZC_TZSC1->MPCWM4AR    = UT_GTZC_RANGE_REG( UT_GTZC_GRANULE_START, UT_GTZC_GRANULE_CNT );

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL( GTZC_FUNCTION_ACTIVE, regionConfig.State );
    TEST_ASSERT_EQUAL_HEX32( ( BKPSRAM_BASE + UT_GTZC_BKP_START ), regionConfig.StartAddress );
    TEST_ASSERT_EQUAL_UINT32( UT_GTZC_BKP_LENGTH, regionConfig.Size );
    TEST_ASSERT_EQUAL( GTZC_NON_SECURE, regionConfig.Security );
    TEST_ASSERT_EQUAL( GTZC_PRIVILEGED, regionConfig.Privilege );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Get_WatermarkRegion() reports a disabled subregion and the security bit.
 *
 * \par Expected results
 * - The subregion is inactive and unprivileged; with the secure access the preset security bit is reported.
 */
void Ut_Gtzc_Get_WatermarkRegion_DisabledRegion_ReturnsInactive( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    gtzc_RegionConfig_t regionConfig;

    GTZC_TZSC1->MPCWM4ACFGR = GTZC_TZSC_MPCWM_CFGR_SEC_Msk;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_WatermarkRegion( GTZC_REGION_BKPSRAM, &regionConfig ) );

    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, regionConfig.State );
    TEST_ASSERT_EQUAL( GTZC_SECURE, regionConfig.Security );
    TEST_ASSERT_EQUAL( GTZC_UNPRIVILEGED, regionConfig.Privilege );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Init() applies a table of watermark regions.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the subregion of the backup SRAM is enabled with the requested range.
 */
void Ut_Gtzc_Init_RegionListWithSecureAccess_WritesRegion( void )
{
#if defined(UT_GTZC_REGION_WRITABLE)
    const gtzc_RegionItem_t list[] =
    {
        { GTZC_REGION_BKPSRAM, { GTZC_FUNCTION_ACTIVE,
                                 ( BKPSRAM_BASE_NS + UT_GTZC_BKP_START ),
                                 UT_GTZC_BKP_LENGTH,
                                 GTZC_NON_SECURE,
                                 GTZC_PRIVILEGED } }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.RegionList    = list;
    config.RegionListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, UtGtzc_Init_Config( &config, FLASH_FUNCTION_ACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_RANGE_REG( UT_GTZC_GRANULE_START, UT_GTZC_GRANULE_CNT ),
                             GTZC_TZSC1->MPCWM4AR );
    TEST_ASSERT_EQUAL_HEX32( ( GTZC_TZSC_MPCWM_CFGR_SREN_Msk | GTZC_TZSC_MPCWM_CFGR_PRIV_Msk ),
                             GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_REGION_WRITABLE */
}


/**
 * \brief   Gtzc_Init() rejects a region table without the secure access before it writes.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register was written (the TrustZone is reported disabled).
 */
void Ut_Gtzc_Init_RegionListWithoutSecureAccess_ReturnsErrorAndWritesNothing( void )
{
#if defined(GTZC_TZIC1)
    const gtzc_RegionItem_t list[] =
    {
        { GTZC_REGION_BKPSRAM, { GTZC_FUNCTION_ACTIVE,
                                 BKPSRAM_BASE_NS,
                                 UT_GTZC_BKP_LENGTH,
                                 GTZC_NON_SECURE,
                                 GTZC_PRIVILEGED } }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.RegionList    = list;
    config.RegionListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4AR );
#else
    TEST_IGNORE_MESSAGE( "The privilege controller needs no secure access" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Init() rejects an invalid region in the table before any module is called.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Init_InvalidRegionInList_ReturnsErrorWithoutAnyCall( void )
{
    const gtzc_RegionItem_t list[] =
    {
        { GTZC_REGION_CNT, { GTZC_FUNCTION_ACTIVE,
                             BKPSRAM_BASE_NS,
                             UT_GTZC_BKP_LENGTH,
                             GTZC_NON_SECURE,
                             GTZC_PRIVILEGED } }
    };
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.RegionList    = list;
    config.RegionListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
}

/* ============================== ILLEGAL ACCESS ============================= */

/** Mask of the sources of the tests: RNG (group 3) and RCC (group 4, always secure resource) */
#define UT_GTZC_SOURCE_G3_MASK               ( GTZC_CFGR3_RNG_Msk )
#define UT_GTZC_SOURCE_G4_MASK               ( GTZC_CFGR4_RCC_Msk )

/** Count of the sources reported by the interrupt tests */
#define UT_GTZC_REPORTED_CNT                 ( 2u )

#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
/**
 * \brief   Initializes the module with the secure access, a callback and the Nvic expectations of the interrupt.
 *
 * \param irqPriority [in] : Interrupt priority of the configuration (GTZC_IRQ_PRIORITY_POLLED: no interrupt).
 */
static void UtGtzc_Init_Callback( gtzc_IrqPrio_t irqPriority )
{
    gtzc_Config_t config = UtGtzc_Get_Config();

    config.IllegalAccessCallback = UtGtzc_IllegalCallback;
    config.IrqPriority           = irqPriority;

    UtGtzc_Expect_Start( FLASH_FUNCTION_ACTIVE );

    if( GTZC_IRQ_PRIORITY_POLLED != irqPriority )
    {
        Nvic_Set_PeriphIrq_Handler_StubWithCallback( UtGtzc_Nvic_HandlerStub );
        Nvic_Set_PeriphIrq_Prio_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, irqPriority, NVIC_REQUEST_OK );
        Nvic_Set_PeriphIrq_Active_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, NVIC_REQUEST_OK );
    }
    else
    {
        /* Polled mode, the interrupt is not configured */
    }

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Init( &config ) );
}
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */


/**
 * \brief   Gtzc_Set_IllegalAccessActive() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Set_IllegalAccessActive_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessActive( GTZC_SOURCE_CNT ) );
}


/**
 * \brief   Gtzc_Set_IllegalAccessActive() needs the secure access (and the TZIC).
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (the TrustZone is reported disabled, on the STM32H503 there is no TZIC).
 */
void Ut_Gtzc_Set_IllegalAccessActive_WithoutSecureAccess_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessActive( UT_GTZC_ANY_SOURCE ) );
#if defined(GTZC_TZIC1)
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER3 );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_IllegalAccessActive() rejects an invalid source.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_IllegalAccessActive_InvalidSource_ReturnsError( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessActive( GTZC_SOURCE_CNT ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER4 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_IllegalAccessActive() sets the interrupt enable bit in the register of the group of the source.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the bits of a peripheral source (group 3) and of a resource source (group 4)
 *   are set in their registers, other bits are kept.
 */
void Ut_Gtzc_Set_IllegalAccessActive_ValidSource_SetsEnableBit( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    GTZC_TZIC1->IER3 = GTZC_CFGR3_CRC_Msk;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_IllegalAccessActive( GTZC_SOURCE_RNG ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_IllegalAccessActive( GTZC_SOURCE_RCC ) );

    TEST_ASSERT_EQUAL_HEX32( ( GTZC_CFGR3_CRC_Msk | UT_GTZC_SOURCE_G3_MASK ), GTZC_TZIC1->IER3 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SOURCE_G4_MASK, GTZC_TZIC1->IER4 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER2 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_IllegalAccessActive() reports an enable bit which did not take the value.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (the read-back of the enable bit is zero).
 */
void Ut_Gtzc_Set_IllegalAccessActive_BitNotTaken_ReturnsError( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_IerLocked ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessActive( GTZC_SOURCE_RNG ) );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_IllegalAccessInactive() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Set_IllegalAccessInactive_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessInactive( GTZC_SOURCE_CNT ) );
}


/**
 * \brief   Gtzc_Set_IllegalAccessInactive() needs the secure access (and the TZIC).
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Set_IllegalAccessInactive_WithoutSecureAccess_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessInactive( UT_GTZC_ANY_SOURCE ) );
}


/**
 * \brief   Gtzc_Set_IllegalAccessInactive() clears only the enable bit of the source.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the bit of the source is cleared and the other bits are kept.
 */
void Ut_Gtzc_Set_IllegalAccessInactive_ValidSource_ClearsEnableBit( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    GTZC_TZIC1->IER3 = UT_GTZC_ALL_BITS;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_IllegalAccessInactive( GTZC_SOURCE_RNG ) );

    TEST_ASSERT_EQUAL_HEX32( ( UT_GTZC_ALL_BITS & ~UT_GTZC_SOURCE_G3_MASK ), GTZC_TZIC1->IER3 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_IllegalAccessInactive() reports an enable bit which stays set.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned when the register keeps the bit set.
 */
void Ut_Gtzc_Set_IllegalAccessInactive_BitNotCleared_ReturnsError( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_IllegalAccessActive( GTZC_SOURCE_RNG ) );
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_IerKeepsBit ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessInactive( GTZC_SOURCE_RNG ) );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Get_IllegalAccessStatus() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Get_IllegalAccessStatus_NotInitialized_ReturnsError( void )
{
    gtzc_FlagState_t flagState;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IllegalAccessStatus( GTZC_SOURCE_CNT, &flagState ) );
}


/**
 * \brief   Gtzc_Get_IllegalAccessStatus() needs the secure access (and the TZIC).
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Get_IllegalAccessStatus_WithoutSecureAccess_ReturnsError( void )
{
    gtzc_FlagState_t flagState;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IllegalAccessStatus( UT_GTZC_ANY_SOURCE, &flagState ) );
}


/**
 * \brief   Gtzc_Get_IllegalAccessStatus() rejects a null pointer and an invalid source.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned in both cases.
 */
void Ut_Gtzc_Get_IllegalAccessStatus_InvalidParameter_ReturnsError( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    gtzc_FlagState_t flagState;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IllegalAccessStatus( GTZC_SOURCE_RNG, GTZC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IllegalAccessStatus( GTZC_SOURCE_CNT, &flagState ) );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Get_IllegalAccessStatus() reads the flag of the source without any side effect.
 *
 * \par Expected results
 * - The flag of the source with the preset status bit is active, the flag of another source is inactive.
 * - The flag clear register is not written.
 */
void Ut_Gtzc_Get_IllegalAccessStatus_FlagSet_ReturnsActive( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    gtzc_FlagState_t flagState;

    GTZC_TZIC1->SR4 = UT_GTZC_SOURCE_G4_MASK;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_IllegalAccessStatus( GTZC_SOURCE_RCC, &flagState ) );
    TEST_ASSERT_EQUAL( GTZC_FLAG_ACTIVE, flagState );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_IllegalAccessStatus( GTZC_SOURCE_RNG, &flagState ) );
    TEST_ASSERT_EQUAL( GTZC_FLAG_INACTIVE, flagState );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR4 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_IllegalAccessClear() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Set_IllegalAccessClear_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessClear( GTZC_SOURCE_CNT ) );
}


/**
 * \brief   Gtzc_Set_IllegalAccessClear() needs the secure access (and the TZIC).
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Set_IllegalAccessClear_WithoutSecureAccess_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessClear( UT_GTZC_ANY_SOURCE ) );
}


/**
 * \brief   Gtzc_Set_IllegalAccessClear() rejects an invalid source.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no register is written.
 */
void Ut_Gtzc_Set_IllegalAccessClear_InvalidSource_ReturnsError( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessClear( GTZC_SOURCE_CNT ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR3 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_IllegalAccessClear() writes only the clear bit of the source (write-1-to-clear register).
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the clear register of the group holds exactly the bit of the source.
 */
void Ut_Gtzc_Set_IllegalAccessClear_ValidSource_WritesClearBitOnly( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_IllegalAccessClear( GTZC_SOURCE_RNG ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SOURCE_G3_MASK, GTZC_TZIC1->FCR3 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR2 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR4 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Init() enables the reports of a table of sources.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the enable bits of the two sources are set.
 */
void Ut_Gtzc_Init_IllegalAccessListWithSecureAccess_EnablesReports( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    const gtzc_IllegalSource_t list[] = { GTZC_SOURCE_RNG, GTZC_SOURCE_RCC };
    gtzc_Config_t              config = UtGtzc_Get_Config();

    config.IllegalAccessList    = list;
    config.IllegalAccessListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, UtGtzc_Init_Config( &config, FLASH_FUNCTION_ACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SOURCE_G3_MASK, GTZC_TZIC1->IER3 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SOURCE_G4_MASK, GTZC_TZIC1->IER4 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Init() rejects an invalid source in the table before any module is called.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Init_InvalidSourceInList_ReturnsErrorWithoutAnyCall( void )
{
    const gtzc_IllegalSource_t list[] = { GTZC_SOURCE_CNT };
    gtzc_Config_t              config = UtGtzc_Get_Config();

    config.IllegalAccessList    = list;
    config.IllegalAccessListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
}


/**
 * \brief   Gtzc_Init() rejects a table of sources without the secure access before it writes.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (the TrustZone is reported disabled) and the module is not initialized.
 */
void Ut_Gtzc_Init_IllegalAccessListWithoutSecureAccess_ReturnsError( void )
{
#if defined(GTZC_TZIC1)
    const gtzc_IllegalSource_t list[] = { GTZC_SOURCE_RNG };
    gtzc_Config_t              config = UtGtzc_Get_Config();
    gtzc_Attribute_t           attribute;

    config.IllegalAccessList    = list;
    config.IllegalAccessListCnt = sizeof( list ) / sizeof( list[ 0u ] );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->IER3 );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
#else
    TEST_IGNORE_MESSAGE( "The line has no illegal access controller (privilege controller)" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Init() rejects a callback without the secure access (the interrupt belongs to the secure state).
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and the module is not initialized.
 */
void Ut_Gtzc_Init_CallbackWithoutSecureAccess_ReturnsError( void )
{
    gtzc_Config_t    config = UtGtzc_Get_Config();
    gtzc_Attribute_t attribute;

    config.IllegalAccessCallback = UtGtzc_IllegalCallback;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, UtGtzc_Init_Config( &config, FLASH_FUNCTION_INACTIVE ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
}


/**
 * \brief   Gtzc_Init() with a callback registers the interrupt handler, sets the priority and enables the interrupt.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the Nvic mock saw the handler, the priority 5 and the activation in this order.
 */
void Ut_Gtzc_Init_CallbackWithSecureAccess_ConfiguresInterrupt( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Callback( UT_GTZC_IRQ_PRIO );

    TEST_ASSERT_NOT_NULL( utGtzc_IsrHandler );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Init() fails and deinitializes the module when the interrupt can not be enabled.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned, the module is not initialized and the interrupt is not disabled again
 *   (it was never enabled).
 */
void Ut_Gtzc_Init_InterruptActivationError_ReturnsErrorAndDeinitializes( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    gtzc_Config_t    config = UtGtzc_Get_Config();
    gtzc_Attribute_t attribute;

    config.IllegalAccessCallback = UtGtzc_IllegalCallback;
    config.IrqPriority           = UT_GTZC_IRQ_PRIO;

    UtGtzc_Expect_Start( FLASH_FUNCTION_ACTIVE );
    Nvic_Set_PeriphIrq_Handler_StubWithCallback( UtGtzc_Nvic_HandlerStub );
    Nvic_Set_PeriphIrq_Prio_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, UT_GTZC_IRQ_PRIO, NVIC_REQUEST_OK );
    Nvic_Set_PeriphIrq_Active_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, NVIC_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( UT_GTZC_PERIPH_G1, &attribute ) );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   The interrupt handler reports every flagged source to the callback and clears the flags.
 *
 * \par Expected results
 * - The callback is called for the RNG and the RCC source (in the order of the source list).
 * - The flag clear registers of the groups 3 and 4 hold the flags that were set, the others are not written.
 */
void Ut_Gtzc_IsrHandler_FlagsSet_ReportsSourcesAndClearsFlags( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Callback( UT_GTZC_IRQ_PRIO );

    GTZC_TZIC1->SR3 = UT_GTZC_SOURCE_G3_MASK;
    GTZC_TZIC1->SR4 = UT_GTZC_SOURCE_G4_MASK;

    utGtzc_IsrHandler();

    TEST_ASSERT_EQUAL_UINT32( UT_GTZC_REPORTED_CNT, utGtzc_CbCnt );
    TEST_ASSERT_EQUAL( GTZC_SOURCE_RNG, utGtzc_CbSource[ 0u ] );
    TEST_ASSERT_EQUAL( GTZC_SOURCE_RCC, utGtzc_CbSource[ 1u ] );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SOURCE_G3_MASK, GTZC_TZIC1->FCR3 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SOURCE_G4_MASK, GTZC_TZIC1->FCR4 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR2 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   The interrupt handler does nothing when no flag is set.
 *
 * \par Expected results
 * - The callback is not called and the flag clear registers are not written.
 */
void Ut_Gtzc_IsrHandler_NoFlag_DoesNothing( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Callback( UT_GTZC_IRQ_PRIO );

    utGtzc_IsrHandler();

    TEST_ASSERT_EQUAL_UINT32( 0u, utGtzc_CbCnt );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR1 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR2 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR3 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR4 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Task() does nothing while the interrupt reports the events.
 *
 * \par Expected results
 * - The callback is not called and the flags are not cleared by the task.
 */
void Ut_Gtzc_Task_InterruptMode_DoesNothing( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Callback( UT_GTZC_IRQ_PRIO );

    GTZC_TZIC1->SR3 = UT_GTZC_SOURCE_G3_MASK;

    Gtzc_Task();

    TEST_ASSERT_EQUAL_UINT32( 0u, utGtzc_CbCnt );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR3 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Task() in the polled mode reports the flagged sources and clears the flags.
 *
 * \par Expected results
 * - The interrupt is not configured (no Nvic call), the callback is called for the source of the group 2 and the
 *   flag clear register of the group 2 holds the flag.
 */
void Ut_Gtzc_Task_PolledMode_ReportsSourcesAndClearsFlags( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Callback( GTZC_IRQ_PRIORITY_POLLED );

    GTZC_TZIC1->SR2 = UT_GTZC_MASK_G2;

    Gtzc_Task();

    TEST_ASSERT_EQUAL_UINT32( 1u, utGtzc_CbCnt );
    TEST_ASSERT_EQUAL( GTZC_SOURCE_USART1, utGtzc_CbSource[ 0u ] );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_MASK_G2, GTZC_TZIC1->FCR2 );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR3 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Task() without a callback leaves the flags for Gtzc_Get_IllegalAccessStatus().
 *
 * \par Expected results
 * - The flag clear registers are not written.
 */
void Ut_Gtzc_Task_NoCallback_LeavesFlags( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    GTZC_TZIC1->SR3 = UT_GTZC_SOURCE_G3_MASK;

    Gtzc_Task();

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR3 );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Task() of a module which is not initialized does nothing.
 *
 * \par Expected results
 * - The callback is not called and no register is written.
 */
void Ut_Gtzc_Task_NotInitialized_DoesNothing( void )
{
#if defined(GTZC_TZIC1)
    GTZC_TZIC1->SR3 = UT_GTZC_SOURCE_G3_MASK;
#endif /* GTZC_TZIC1 */

    Gtzc_Task();

    TEST_ASSERT_EQUAL_UINT32( 0u, utGtzc_CbCnt );
#if defined(GTZC_TZIC1)
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZIC1->FCR3 );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Deinit() disables the interrupt which the module enabled.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the Nvic mock saw the deactivation of the interrupt.
 */
void Ut_Gtzc_Deinit_InterruptEnabled_DisablesInterrupt( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Callback( UT_GTZC_IRQ_PRIO );

    Nvic_Set_PeriphIrq_Inactive_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, NVIC_REQUEST_OK );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Deinit() );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_IrqPriority() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no module call happened.
 */
void Ut_Gtzc_Set_IrqPriority_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IrqPriority( UT_GTZC_IRQ_PRIO ) );
}


/**
 * \brief   Gtzc_Set_IrqPriority() needs the secure access (and the TZIC).
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and no Nvic call happened.
 */
void Ut_Gtzc_Set_IrqPriority_WithoutSecureAccess_ReturnsError( void )
{
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IrqPriority( UT_GTZC_IRQ_PRIO ) );
}


/**
 * \brief   Gtzc_Set_IrqPriority() forwards the priority to the Nvic module and reports its error.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK when the Nvic mock accepts the priority, GTZC_REQUEST_ERROR when it fails.
 */
void Ut_Gtzc_Set_IrqPriority_SecureAccess_ForwardsToNvic( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    Nvic_Set_PeriphIrq_Prio_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, UT_GTZC_IRQ_PRIO, NVIC_REQUEST_OK );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_IrqPriority( UT_GTZC_IRQ_PRIO ) );

    Nvic_Set_PeriphIrq_Prio_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, UT_GTZC_IRQ_PRIO, NVIC_REQUEST_ERROR );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IrqPriority( UT_GTZC_IRQ_PRIO ) );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Get_IrqPriority() rejects a module which is not initialized, a null pointer and a missing access.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned in every case.
 */
void Ut_Gtzc_Get_IrqPriority_InvalidState_ReturnsError( void )
{
    gtzc_IrqPrio_t irqPriority;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IrqPriority( &irqPriority ) );

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IrqPriority( GTZC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IrqPriority( &irqPriority ) );
}


/**
 * \brief   Gtzc_Get_IrqPriority() returns the priority of the Nvic module and reports its error.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK and the priority 5 when the Nvic mock returns it, GTZC_REQUEST_ERROR when it fails.
 */
void Ut_Gtzc_Get_IrqPriority_SecureAccess_ReadsFromNvic( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    static nvic_IrqPrio_t prioRet = UT_GTZC_IRQ_PRIO;
    gtzc_IrqPrio_t        irqPriority = 0u;

    UtGtzc_Init_Tz();

    Nvic_Get_PeriphIrq_Prio_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, GTZC_NULL_PTR, NVIC_REQUEST_OK );
    Nvic_Get_PeriphIrq_Prio_IgnoreArg_irqPrio();
    Nvic_Get_PeriphIrq_Prio_ReturnThruPtr_irqPrio( &prioRet );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_IrqPriority( &irqPriority ) );
    TEST_ASSERT_EQUAL_UINT32( UT_GTZC_IRQ_PRIO, irqPriority );

    Nvic_Get_PeriphIrq_Prio_ExpectAndReturn( NVIC_PERIPH_IRQ_GTZC, GTZC_NULL_PTR, NVIC_REQUEST_ERROR );
    Nvic_Get_PeriphIrq_Prio_IgnoreArg_irqPrio();
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IrqPriority( &irqPriority ) );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}

/* ================================== LOCK =================================== */

/** Mask of the lock bits of the super-blocks of an SRAM of the given size */
#define UT_GTZC_SUPER_MASK( size )           ( ( 1u << ( ( ( (size) / GTZC_SRAM_BLOCK_SIZE_BYTE ) + \
                                                           ( UT_GTZC_BLOCK_SUPER_CNT - 1u ) ) / \
                                                         UT_GTZC_BLOCK_SUPER_CNT ) ) - 1u )

/** Value of the control register of an MPCBB with the global lock bit set */
#define UT_GTZC_GLOCK                        ( 1u )

/**
 * \brief   Gtzc_Set_ConfigLock() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Set_ConfigLock_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_ConfigLock() );
}


/**
 * \brief   Gtzc_Set_ConfigLock() needs the secure access on a line with the TrustZone.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned (the TrustZone is reported disabled) and no lock bit is set.
 */
void Ut_Gtzc_Set_ConfigLock_WithoutSecureAccess_ReturnsError( void )
{
#if defined(GTZC_TZIC1)
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_ConfigLock() );

    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->CR );
    TEST_ASSERT_EQUAL_HEX32( 0u, GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "The privilege controller needs no secure access" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Set_ConfigLock() locks the TZSC, every MPCBB and every watermark subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, the lock bit of the TZSC is set, the super-block lock bits and the global
 *   lock bit of the MPCBB1 and MPCBB2 are set and the lock bit of the subregion of the backup SRAM is set.
 */
void Ut_Gtzc_Set_ConfigLock_SecureAccess_LocksEverything( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_ConfigLock() );

    TEST_ASSERT_EQUAL_HEX32( GTZC_TZSC_CR_LCK_Msk, GTZC_TZSC1->CR );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SUPER_MASK( SRAM1_SIZE ), GTZC_MPCBB1->CFGLOCKR1 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_SUPER_MASK( SRAM2_SIZE ), GTZC_MPCBB2->CFGLOCKR1 );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_GLOCK, GTZC_MPCBB1->CR );
    TEST_ASSERT_EQUAL_HEX32( UT_GTZC_GLOCK, GTZC_MPCBB2->CR );
    TEST_ASSERT_EQUAL_HEX32( GTZC_TZSC_MPCWM_CFGR_SRLOCK_Msk, GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_ConfigLock() reports a lock bit which did not take the value.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned when the control register of the TZSC does not keep the lock bit.
 */
void Ut_Gtzc_Set_ConfigLock_TzscLockNotTaken_ReturnsError( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( UtGtzc_HwModel_TzscLockIgnored ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_ConfigLock() );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Set_ConfigLock() on the privilege controller locks the subregion of the backup SRAM.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and the lock bit of the subregion is set (the STM32H503 has no other lock).
 */
void Ut_Gtzc_Set_ConfigLock_PrivilegeController_LocksSubregion( void )
{
#if !defined(GTZC_TZIC1)
    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Set_ConfigLock() );

    TEST_ASSERT_EQUAL_HEX32( GTZC_TZSC_MPCWM_CFGR_SRLOCK_Msk, GTZC_TZSC1->MPCWM4ACFGR );
#else
    TEST_IGNORE_MESSAGE( "The line has the TrustZone" );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Get_LockState() of a module which is not initialized is rejected.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned.
 */
void Ut_Gtzc_Get_LockState_NotInitialized_ReturnsError( void )
{
    gtzc_LockState_t lockState;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_LockState( &lockState ) );
}


/**
 * \brief   Gtzc_Get_LockState() rejects a null pointer and needs the secure access on a line with the TrustZone.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned for a null pointer; on a line with the TrustZone also without the secure access.
 */
void Ut_Gtzc_Get_LockState_InvalidState_ReturnsError( void )
{
    gtzc_LockState_t lockState;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_LockState( GTZC_NULL_PTR ) );
#if defined(GTZC_TZIC1)
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_LockState( &lockState ) );
#else
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_LockState( &lockState ) );
#endif /* GTZC_TZIC1 */
}


/**
 * \brief   Gtzc_Get_LockState() reports the locks which are set.
 *
 * \details Only the lock bit of the TZSC is set at first, then the global lock of the MPCBB2 only, then all
 *          lock bits of the MPCBB2 and of the subregion of the backup SRAM.
 *
 * \par Expected results
 * - The TZSC lock is reported, an SRAM is reported locked only when the global lock and every super-block lock
 *   bit are set, a subregion when its lock bit is set.
 */
void Ut_Gtzc_Get_LockState_LocksSet_ReportsLocks( void )
{
#if defined(UT_GTZC_SECURE_ACCESS_POSSIBLE)
    gtzc_LockState_t lockState;

    GTZC_TZSC1->CR = GTZC_TZSC_CR_LCK_Msk;

    UtGtzc_Init_Tz();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_LockState( &lockState ) );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_ACTIVE, lockState.Periph );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Sram[ GTZC_SRAM_2 ] );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Region[ GTZC_REGION_BKPSRAM ] );

    GTZC_MPCBB2->CR = UT_GTZC_GLOCK;
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_LockState( &lockState ) );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Sram[ GTZC_SRAM_2 ] );

    GTZC_MPCBB2->CFGLOCKR1          = UT_GTZC_SUPER_MASK( SRAM2_SIZE );
    GTZC_TZSC1->MPCWM4ACFGR         = GTZC_TZSC_MPCWM_CFGR_SRLOCK_Msk;
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_LockState( &lockState ) );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_ACTIVE, lockState.Sram[ GTZC_SRAM_2 ] );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Sram[ GTZC_SRAM_1 ] );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_ACTIVE, lockState.Region[ GTZC_REGION_BKPSRAM ] );
#else
    TEST_IGNORE_MESSAGE( "Needs the secure access (secure state build on a line with the TrustZone)" );
#endif /* UT_GTZC_SECURE_ACCESS_POSSIBLE */
}


/**
 * \brief   Gtzc_Get_LockState() on the privilege controller reports the lock of the subregion.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned, only the subregion of the backup SRAM is reported locked.
 */
void Ut_Gtzc_Get_LockState_PrivilegeController_ReportsSubregionLock( void )
{
#if !defined(GTZC_TZIC1)
    gtzc_LockState_t lockState;

    GTZC_TZSC1->MPCWM4ACFGR = GTZC_TZSC_MPCWM_CFGR_SRLOCK_Msk;

    UtGtzc_Init_Plain();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_LockState( &lockState ) );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Periph );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Sram[ GTZC_SRAM_1 ] );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_ACTIVE, lockState.Region[ GTZC_REGION_BKPSRAM ] );
#else
    TEST_IGNORE_MESSAGE( "The line has the TrustZone" );
#endif /* GTZC_TZIC1 */
}
