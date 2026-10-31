/**
 * \author Mr.Nobody
 * \file ItTest_Gtzc.c
 * \ingroup Gtzc
 * \brief Integration tests of the Gtzc module on target.
 *
 * The Gtzc module runs on the MCU together with the real GTZC (TZSC, MPCBB, TZIC), FLASH and RCC hardware. The
 * tests need no board wiring and no fixture feature. The firmware is built for the nonsecure state, so the tests
 * prove what the nonsecure code can do: the module reads the TrustZone state of the Flash module and enables the
 * clock of the controller, the attributes of a peripheral and an SRAM block are read, the watermark regions are read
 * (STM32H503) or rejected (the lines with the TrustZone, secure access only), the
 * privilege attribute of a peripheral that is already in its security state is changed and restored, and the
 * functions that need the secure access (illegal access reports, interrupt priority, lock state on the lines with
 * the TrustZone) report an error without touching a register.
 *
 * Used resources:
 * - GTZC (TZSC, MPCBB1), FLASH (option bytes read for the TrustZone state), RCC (GTZC clock)
 *
 * \note On STM32H503 (no TrustZone, privilege controller) the lock state is readable and every illegal access
 *       source is invalid, the tests handle both cases by the CMSIS macro GTZC_TZIC1.
 * \note The tests of the secure only functions (lock, illegal access reports, secure attributes) are ignored by
 *       `TEST_IGNORE_MESSAGE` when the firmware is built for the secure state.
 * \note The tests run on the boards of the IT agent (STM32H503, STM32H533, STM32H563).
 */

/* ============================= INCLUDES =================================== */
#include "unity.h"                          /* Unity testing framework        */
#include "IntegrationTesting.h"             /* Integration testing on target  */
#include "Gtzc_Port.h"                      /* Module under test              */
#include "Flash_Port.h"                     /* TrustZone state of the options */
/* ============================= TYPEDEFS =================================== */

/* ======================= FORWARD DECLARATIONS ============================= */

static void ItGtzc_Init_Module( void );

/* ========================= SYMBOLIC CONSTANTS ============================= */

/** Peripheral used by the attribute tests (present on every line) */
#define IT_GTZC_PERIPH                      ( GTZC_PERIPH_TIM2 )

/** Index of the SRAM block read by the tests */
#define IT_GTZC_BLOCK_IDX                   ( 0u )

/** Message of a test that needs the nonsecure state build */
#define IT_GTZC_SECURE_BUILD_MSG            "The firmware is built for the secure state."

/* ============================= TEST SETUP ================================= */

void setUp( void )
{
    /* No per-test state */
}


void tearDown( void )
{
    /* Peripheral state is cleared by system reset after the test case */
}

/* ========================== LOCAL FUNCTIONS ================================ */

/**
 * \brief Initializes the Flash module (TrustZone state) and the Gtzc module with the default configuration.
 */
static void ItGtzc_Init_Module( void )
{
    flash_Config_t flashConfig;
    gtzc_Config_t  gtzcConfig;

    TEST_ASSERT_EQUAL( FLASH_REQUEST_OK, Flash_Get_DefaultConfig( &flashConfig ) );
    TEST_ASSERT_EQUAL( FLASH_REQUEST_OK, Flash_Init( &flashConfig ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_DefaultConfig( &gtzcConfig ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Init( &gtzcConfig ) );
}

/* ============================== TEST CASES ================================ */

/**
 * \brief   Gtzc_Get_ModuleVersion() returns the version of the module.
 *
 * \par Expected results
 * - Version is 1.0.0.
 */
void It_Gtzc_Get_ModuleVersion_ReturnsVersion( void )
{
    gtzc_ModuleVersion_t version = Gtzc_Get_ModuleVersion();

    TEST_ASSERT_EQUAL_UINT8( 1u, version.Major );
    TEST_ASSERT_EQUAL_UINT8( 0u, version.Minor );
    TEST_ASSERT_EQUAL_UINT8( 0u, version.Patch );
}


/**
 * \brief   Gtzc_Init() needs the Flash module (TrustZone state).
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned and the module is not initialized.
 */
void It_Gtzc_Init_FlashNotInitialized_ReturnsError( void )
{
    gtzc_Config_t    config;
    gtzc_Attribute_t attribute;

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( IT_GTZC_PERIPH, &attribute ) );
}


/**
 * \brief   Gtzc_Init() and Gtzc_Deinit() with the default configuration.
 *
 * \par Expected results
 * - The module initializes, a second initialization and a second deinitialization are rejected.
 */
void It_Gtzc_Init_DefaultConfig_InitDeinitOk( void )
{
    gtzc_Config_t config;

    ItGtzc_Init_Module();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Init( &config ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Deinit() );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Deinit() );
}


/**
 * \brief   Gtzc_Get_PeriphAttribute() reads the attributes of a peripheral.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned and both attributes are valid items; a null pointer is rejected.
 */
void It_Gtzc_Get_PeriphAttribute_Periph_ReadsAttribute( void )
{
    gtzc_Attribute_t attribute;

    ItGtzc_Init_Module();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( IT_GTZC_PERIPH, &attribute ) );
    TEST_ASSERT_LESS_OR_EQUAL_UINT32( GTZC_SECURE, attribute.Security );
    TEST_ASSERT_LESS_OR_EQUAL_UINT32( GTZC_PRIVILEGED, attribute.Privilege );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_PeriphAttribute( IT_GTZC_PERIPH, GTZC_NULL_PTR ) );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() changes the privilege attribute of a peripheral and restores it.
 *
 * The security attribute is kept (a change of the security attribute needs the secure access).
 *
 * \par Expected results
 * - The privilege attribute reads back as requested, the original attributes are restored.
 */
void It_Gtzc_Set_PeriphAttribute_PrivilegeOnly_ReadsBack( void )
{
    gtzc_Attribute_t original;
    gtzc_Attribute_t attribute;

    ItGtzc_Init_Module();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( IT_GTZC_PERIPH, &original ) );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttribute( IT_GTZC_PERIPH, original.Security, GTZC_PRIVILEGED ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( IT_GTZC_PERIPH, &attribute ) );
    TEST_ASSERT_EQUAL( original.Security, attribute.Security );
    TEST_ASSERT_EQUAL( GTZC_PRIVILEGED, attribute.Privilege );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttribute( IT_GTZC_PERIPH, original.Security, GTZC_UNPRIVILEGED ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_PeriphAttribute( IT_GTZC_PERIPH, &attribute ) );
    TEST_ASSERT_EQUAL( GTZC_UNPRIVILEGED, attribute.Privilege );

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK,
                       Gtzc_Set_PeriphAttribute( IT_GTZC_PERIPH, original.Security, original.Privilege ) );
}


/**
 * \brief   Gtzc_Set_PeriphAttribute() rejects an invalid parameter.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned for an invalid peripheral.
 */
void It_Gtzc_Set_PeriphAttribute_InvalidPeriph_ReturnsError( void )
{
    ItGtzc_Init_Module();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Set_PeriphAttribute( GTZC_PERIPH_CNT, GTZC_NON_SECURE, GTZC_UNPRIVILEGED ) );
}


/**
 * \brief   Gtzc_Get_SramBlockAttribute() reads the attributes of an SRAM block.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned for the first block of the SRAM1; a null pointer and an invalid SRAM are rejected.
 */
void It_Gtzc_Get_SramBlockAttribute_FirstBlock_ReadsAttribute( void )
{
    gtzc_Attribute_t attribute;

    ItGtzc_Init_Module();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_SramBlockAttribute( GTZC_SRAM_1, IT_GTZC_BLOCK_IDX, &attribute ) );
    TEST_ASSERT_LESS_OR_EQUAL_UINT32( GTZC_SECURE, attribute.Security );
    TEST_ASSERT_LESS_OR_EQUAL_UINT32( GTZC_PRIVILEGED, attribute.Privilege );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Get_SramBlockAttribute( GTZC_SRAM_1, IT_GTZC_BLOCK_IDX, GTZC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR,
                       Gtzc_Get_SramBlockAttribute( GTZC_SRAM_CNT, IT_GTZC_BLOCK_IDX, &attribute ) );
}


/**
 * \brief   Gtzc_Get_WatermarkRegion() reads every watermark region of the line.
 *
 * \par Expected results
 * - GTZC_REQUEST_OK is returned for every region on the line without the TrustZone (STM32H503), an invalid region
 *   is rejected. On the lines with the TrustZone the registers of the watermark controller are secure access only
 *   (the module contract), so every region reports GTZC_REQUEST_ERROR in the nonsecure state build.
 */
void It_Gtzc_Get_WatermarkRegion_AllRegions_ReadsConfig( void )
{
    gtzc_RegionConfig_t regionConfig;
#if defined(GTZC_TZIC1) && \
    ( !defined(__ARM_FEATURE_CMSE) || \
      ( 3 != __ARM_FEATURE_CMSE ) )
    const gtzc_RequestState_t expectedState = GTZC_REQUEST_ERROR;
#else
    const gtzc_RequestState_t expectedState = GTZC_REQUEST_OK;
#endif

    ItGtzc_Init_Module();

    for( gtzc_Region_t region = 0u; ( GTZC_REGION_CNT > region ); region++ )
    {
        TEST_ASSERT_EQUAL( expectedState, Gtzc_Get_WatermarkRegion( region, &regionConfig ) );
    }

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_WatermarkRegion( GTZC_REGION_CNT, &regionConfig ) );
}


/**
 * \brief   Illegal access reports need the secure access.
 *
 * \par Expected results
 * - GTZC_REQUEST_ERROR is returned by the enable, disable, clear and status functions and by the priority
 *   functions in the nonsecure state build.
 */
void It_Gtzc_Set_IllegalAccessActive_NonSecureBuild_ReturnsError( void )
{
#if !defined(__ARM_FEATURE_CMSE) || \
    ( 3 != __ARM_FEATURE_CMSE )
#if defined(GTZC_TZIC1)
    const gtzc_IllegalSource_t source = GTZC_SOURCE_TIM2;
#else
    const gtzc_IllegalSource_t source = GTZC_SOURCE_CNT;
#endif /* GTZC_TZIC1 */
    gtzc_FlagState_t flagState;
    gtzc_IrqPrio_t   irqPriority;

    ItGtzc_Init_Module();

    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessActive( source ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessInactive( source ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IllegalAccessStatus( source, &flagState ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IllegalAccessClear( source ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Set_IrqPriority( 0u ) );
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_IrqPriority( &irqPriority ) );
#else
    TEST_IGNORE_MESSAGE( IT_GTZC_SECURE_BUILD_MSG );
#endif /* __ARM_FEATURE_CMSE */
}


/**
 * \brief   Gtzc_Get_LockState() after the reset.
 *
 * \par Expected results
 * - No lock is set after the reset; on the lines with the TrustZone the nonsecure code can not read the locks
 *   and GTZC_REQUEST_ERROR is returned.
 */
void It_Gtzc_Get_LockState_AfterReset_NoLockSet( void )
{
#if !defined(__ARM_FEATURE_CMSE) || \
    ( 3 != __ARM_FEATURE_CMSE )
    gtzc_LockState_t lockState;

    ItGtzc_Init_Module();

#if defined(GTZC_TZIC1)
    TEST_ASSERT_EQUAL( GTZC_REQUEST_ERROR, Gtzc_Get_LockState( &lockState ) );
#else
    TEST_ASSERT_EQUAL( GTZC_REQUEST_OK, Gtzc_Get_LockState( &lockState ) );
    TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Periph );

    for( gtzc_Sram_t sram = 0u; ( GTZC_SRAM_CNT > sram ); sram++ )
    {
        TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Sram[ sram ] );
    }

    for( gtzc_Region_t region = 0u; ( GTZC_REGION_CNT > region ); region++ )
    {
        TEST_ASSERT_EQUAL( GTZC_FUNCTION_INACTIVE, lockState.Region[ region ] );
    }
#endif /* GTZC_TZIC1 */
#else
    TEST_IGNORE_MESSAGE( IT_GTZC_SECURE_BUILD_MSG );
#endif /* __ARM_FEATURE_CMSE */
}
