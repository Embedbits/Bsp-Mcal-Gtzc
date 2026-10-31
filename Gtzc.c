/**
 * \author Mr.Nobody
 * \file Gtzc.c
 * \ingroup Gtzc
 * \brief Gtzc module main functionality (STM32H5)
 *
 * Implements the configuration of the global TrustZone controller (STM32H5 with the TrustZone) and of the
 * global privilege controller (STM32H503): the security and privilege attributes of the peripherals (TZSC),
 * the block based protection of the internal SRAMs (MPCBB), the watermark regions of the external memories
 * and of the backup SRAM (MPCWM subregions of the TZSC), the illegal access reports (TZIC) and the lock of
 * the configuration.
 *
 * \note Secure and nonsecure state: the registers which set a security attribute and the whole TZIC are
 *       writable by secure code only. The module is built either for the secure state (the compiler
 *       defines __ARM_FEATURE_CMSE as 3, the secure register aliases are used) or for the nonsecure
 *       state (the default of the project builds). Every function which needs the secure access returns
 *       GTZC_REQUEST_ERROR when the code is not built for the secure state or when the TrustZone is not
 *       enabled (the state is read from the Flash module by \ref Gtzc_Init); the functions which only
 *       read attributes and the privilege attribute of nonsecure resources stay available.
 *
 * \note The attribute configuration stays in force after \ref Gtzc_Deinit : the module neither reverts
 *       an attribute nor switches the controller clock off (it is not stated that the protection stays
 *       in force with the clock off).
 *
 */
/* ============================== INCLUDES ================================== */
#include "Gtzc.h"                           /* Own header include             */
#include "Gtzc_Reg.h"                       /* Register access of the module  */
#include "Rcc_Port.h"                       /* RCC Port module definitions    */
#include "Nvic_Port.h"                      /* NVIC Port module definitions   */
#include "Flash_Port.h"                     /* Flash Port module definitions  */
#include "Stm32.h"                          /* GTZC registers definition      */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** \brief Major version of the module */
#define GTZC_VERSION_MAJOR            ( 1u )

/** \brief Minor version of the module */
#define GTZC_VERSION_MINOR            ( 0u )

/** \brief Patch version of the module */
#define GTZC_VERSION_PATCH            ( 0u )

/** \brief Register value with all bits set */
#define GTZC_REG_ALL_BITS             ( 0xFFFFFFFFu )

/** \brief Register value without any bit set */
#define GTZC_REG_NO_BITS              ( 0u )

/** \brief The only instance of a register array which is not an SRAM or a region */
#define GTZC_REG_NO_INST              ( 0u )

/** \brief The only index of a register array with a single register */
#define GTZC_REG_NO_IDX               ( 0u )

/** \brief MPCBB control register: lock of the control register until the next reset (RM0481 5.8.2 GLOCK) */
#define GTZC_MPCBB_CR_GLOCK           ( 1u )

/** \brief Region index used by the sibling table for a region without a sibling subregion */
#define GTZC_REGION_NO_SIBLING        ( GTZC_REGION_CNT )

/** \brief Secure alias of a memory base address (the line without the TrustZone has the nonsecure alias only) */
#if defined(GTZC_TZIC1)
#define GTZC_BASE_S( base )           base##_S
#else
#define GTZC_BASE_S( base )           base##_NS
#endif

/** \brief Type of the build: the code is built for the secure state (CMSE) or for the nonsecure state */
#if defined(__ARM_FEATURE_CMSE) && \
    ( 3 == __ARM_FEATURE_CMSE )
#define GTZC_SECURE_STATE_BUILD       ( GTZC_FUNCTION_ACTIVE )
#else
#define GTZC_SECURE_STATE_BUILD       ( GTZC_FUNCTION_INACTIVE )
#endif

/* ============================== TYPEDEFS ================================== */

/** \brief State of the module */
typedef struct
{
    gtzc_FunctionState_t           Initialized; /**< Active when \ref Gtzc_Init succeeded                         */
    gtzc_FunctionState_t           TzActive;    /**< Active when the TrustZone is enabled (option bytes)          */
    gtzc_FunctionState_t           IrqActive;   /**< Active when the illegal access interrupt is enabled in NVIC  */
    gtzc_IllegalAccessCallback_t * Callback;    /**< Illegal access callback of the configuration                 */
}   gtzc_Instance_t;

/* =========================== LOCAL VARIABLES ============================== */

/** \brief State of the module */
static gtzc_Instance_t gtzc_Instance =
{
    GTZC_FUNCTION_INACTIVE,
    GTZC_FUNCTION_INACTIVE,
    GTZC_FUNCTION_INACTIVE,
    GTZC_NULL_PTR
};

/** \brief Window and granularity of the block based protection of every SRAM, indexed by gtzc_Sram_t */
static const gtzc_MemWindow_t gtzc_SramWindow[ GTZC_SRAM_CNT ] =
{
#if defined(GTZC_MPCBB1)
    { SRAM1_BASE_NS, GTZC_BASE_S( SRAM1_BASE ), SRAM1_SIZE, GTZC_SRAM_BLOCK_SIZE_BYTE }, /**< GTZC_SRAM_1 */
#endif
#if defined(GTZC_MPCBB2)
    { SRAM2_BASE_NS, GTZC_BASE_S( SRAM2_BASE ), SRAM2_SIZE, GTZC_SRAM_BLOCK_SIZE_BYTE }, /**< GTZC_SRAM_2 */
#endif
#if defined(GTZC_MPCBB3)
    { SRAM3_BASE_NS, GTZC_BASE_S( SRAM3_BASE ), SRAM3_SIZE, GTZC_SRAM_BLOCK_SIZE_BYTE }, /**< GTZC_SRAM_3 */
#endif
#if defined(GTZC_MPCBB4)
    { SRAM4_BASE_NS, GTZC_BASE_S( SRAM4_BASE ), SRAM4_SIZE, GTZC_SRAM_BLOCK_SIZE_BYTE }, /**< GTZC_SRAM_4 */
#endif
#if defined(GTZC_MPCBB5)
    { SRAM5_BASE_NS, GTZC_BASE_S( SRAM5_BASE ), SRAM5_SIZE, GTZC_SRAM_BLOCK_SIZE_BYTE }, /**< GTZC_SRAM_5 */
#endif
};

_Static_assert( ( sizeof( gtzc_SramWindow ) / sizeof( gtzc_MemWindow_t ) ) == GTZC_SRAM_CNT,
                 "Gtzc: gtzc_SramWindow has incorrect size." );


/** \brief Memory window and granularity of every watermark region, indexed by gtzc_Region_t */
static const gtzc_MemWindow_t gtzc_RegionWindow[ GTZC_REGION_CNT ] =
{
#if defined(OCTOSPI1)
    { OCTOSPI1_BASE, OCTOSPI1_BASE, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE }, /**< OCTOSPI1_A */
    { OCTOSPI1_BASE, OCTOSPI1_BASE, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE }, /**< OCTOSPI1_B */
#endif
#if defined(FMC_Bank1_R)
    { FMC_BANK1, FMC_BANK1, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE },         /**< FMC_NOR_A  */
    { FMC_BANK1, FMC_BANK1, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE },         /**< FMC_NOR_B  */
#endif
#if defined(FMC_Bank3_R)
    { FMC_BANK3, FMC_BANK3, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE },         /**< FMC_NAND   */
#endif
#if defined(FMC_Bank5_6_R)
    { FMC_SDRAM_BANK_1, FMC_SDRAM_BANK_1, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE },
                                                                                                 /**< FMC_SDRAM_1 */
#endif
    { BKPSRAM_BASE_NS, GTZC_BASE_S( BKPSRAM_BASE ), BKPSRAM_SIZE, GTZC_REGION_GRANULE_BKPSRAM_BYTE }, /**< BKPSRAM */
#if defined(FMC_Bank5_6_R)
    { FMC_SDRAM_BANK_2, FMC_SDRAM_BANK_2, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE },
                                                                                                 /**< FMC_SDRAM_2 */
#endif
#if defined(OCTOSPI2)
    { OCTOSPI2_BASE, OCTOSPI2_BASE, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE }, /**< OCTOSPI2_A */
    { OCTOSPI2_BASE, OCTOSPI2_BASE, GTZC_REGION_WINDOW_EXT_BYTE, GTZC_REGION_GRANULE_EXT_BYTE }, /**< OCTOSPI2_B */
#endif
};

_Static_assert( ( sizeof( gtzc_RegionWindow ) / sizeof( gtzc_MemWindow_t ) ) == GTZC_REGION_CNT,
                 "Gtzc: gtzc_RegionWindow has incorrect size." );


/** \brief The other subregion of the same memory (the subregions A and B of one memory must not overlap),
 *         indexed by gtzc_Region_t */
static const gtzc_Region_t gtzc_RegionSibling[ GTZC_REGION_CNT ] =
{
#if defined(OCTOSPI1)
    GTZC_REGION_OCTOSPI1_B , /**< Sibling of GTZC_REGION_OCTOSPI1_A */
    GTZC_REGION_OCTOSPI1_A , /**< Sibling of GTZC_REGION_OCTOSPI1_B */
#endif
#if defined(FMC_Bank1_R)
    GTZC_REGION_FMC_NOR_B  , /**< Sibling of GTZC_REGION_FMC_NOR_A  */
    GTZC_REGION_FMC_NOR_A  , /**< Sibling of GTZC_REGION_FMC_NOR_B  */
#endif
#if defined(FMC_Bank3_R)
    GTZC_REGION_NO_SIBLING , /**< GTZC_REGION_FMC_NAND has no sibling */
#endif
#if defined(FMC_Bank5_6_R)
    GTZC_REGION_NO_SIBLING , /**< GTZC_REGION_FMC_SDRAM_1 has no sibling */
#endif
    GTZC_REGION_NO_SIBLING , /**< GTZC_REGION_BKPSRAM has no sibling */
#if defined(FMC_Bank5_6_R)
    GTZC_REGION_NO_SIBLING , /**< GTZC_REGION_FMC_SDRAM_2 has no sibling */
#endif
#if defined(OCTOSPI2)
    GTZC_REGION_OCTOSPI2_B , /**< Sibling of GTZC_REGION_OCTOSPI2_A */
    GTZC_REGION_OCTOSPI2_A , /**< Sibling of GTZC_REGION_OCTOSPI2_B */
#endif
};

_Static_assert( ( sizeof( gtzc_RegionSibling ) / sizeof( gtzc_Region_t ) ) == GTZC_REGION_CNT,
                 "Gtzc: gtzc_RegionSibling has incorrect size." );

/* ======================== FORWARD DECLARATIONS ============================ */

static gtzc_FunctionState_t GtzcPriv_Get_SecureAccess   ( void );
static gtzc_RequestState_t  GtzcPriv_Check_Initialized  ( void );
static gtzc_RequestState_t  GtzcPriv_Check_PeriphItem   ( gtzc_Periph_t periph,
                                                          gtzc_Security_t security,
                                                          gtzc_Privilege_t privilege );
static void                 GtzcPriv_Read_PeriphAttr    ( gtzc_RegIdx_t regIdx,
                                                          uint32_t bitMask,
                                                          gtzc_Attribute_t * const attribute );
static gtzc_RequestState_t  GtzcPriv_Check_PeriphRequest( gtzc_Periph_t periph,
                                                          gtzc_Security_t security,
                                                          gtzc_Privilege_t privilege );
static gtzc_RequestState_t  GtzcPriv_Write_PeriphAttr   ( gtzc_Periph_t periph,
                                                          gtzc_Security_t security,
                                                          gtzc_Privilege_t privilege );
static gtzc_RequestState_t  GtzcPriv_Check_List         ( const void * const list,
                                                          gtzc_ListCnt_t listCnt );
static gtzc_RequestState_t  GtzcPriv_Check_Config       ( const gtzc_Config_t * const gtzcConfig );
static gtzc_RequestState_t  GtzcPriv_Start              ( void );
static gtzc_RequestState_t  GtzcPriv_Check_Requests     ( const gtzc_Config_t * const gtzcConfig );
static gtzc_RequestState_t  GtzcPriv_Apply_Config       ( const gtzc_Config_t * const gtzcConfig );
#if defined(GTZC_TZIC1)
static uint32_t             GtzcPriv_Get_SuperMask      ( gtzc_Sram_t sram );
#endif /* GTZC_TZIC1 */
static gtzc_RequestState_t  GtzcPriv_Get_WindowOffset   ( const gtzc_MemWindow_t * const window,
                                                          gtzc_Address_t address,
                                                          gtzc_Size_t * const offset );
static gtzc_RequestState_t  GtzcPriv_Calc_Range         ( const gtzc_MemWindow_t * const window,
                                                          gtzc_Address_t startAddress,
                                                          gtzc_Size_t size,
                                                          gtzc_Cnt_t * const firstUnit,
                                                          gtzc_Cnt_t * const unitCnt );
static gtzc_RequestState_t  GtzcPriv_Check_SramItem     ( gtzc_Sram_t sram,
                                                          gtzc_Security_t security,
                                                          gtzc_Privilege_t privilege );
static gtzc_RequestState_t  GtzcPriv_Apply_SramBlocks   ( gtzc_Sram_t sram,
                                                          gtzc_Cnt_t firstBlock,
                                                          gtzc_Cnt_t blockCnt,
                                                          gtzc_Security_t security,
                                                          gtzc_Privilege_t privilege,
                                                          gtzc_FunctionState_t apply );
static gtzc_RequestState_t  GtzcPriv_Apply_SramRange    ( const gtzc_SramRange_t * const sramRange,
                                                          gtzc_FunctionState_t apply );
static gtzc_RequestState_t  GtzcPriv_Check_RegionItem   ( gtzc_Region_t region,
                                                          const gtzc_RegionConfig_t * const regionConfig );
static gtzc_RequestState_t  GtzcPriv_Apply_Region       ( gtzc_Region_t region,
                                                          const gtzc_RegionConfig_t * const regionConfig,
                                                          gtzc_FunctionState_t apply );
static gtzc_RequestState_t  GtzcPriv_Check_Tzic         ( void );
static gtzc_RequestState_t  GtzcPriv_Set_IllegalEnable  ( gtzc_IllegalSource_t source,
                                                          gtzc_FunctionState_t enable );
static void                 GtzcPriv_Handle_IllegalAccess( void );
#if defined(GTZC_TZIC1)
static void                 Gtzc_Isr                    ( void );
#endif /* GTZC_TZIC1 */

/* ========================== PRIVATE FUNCTIONS ============================== */

/**
 * \brief Tells whether the registers with the secure access only can be written
 *
 * \return GTZC_FUNCTION_ACTIVE when the code is built for the secure state and the TrustZone is enabled.
 */
static gtzc_FunctionState_t GtzcPriv_Get_SecureAccess( void )
{
    gtzc_FunctionState_t secureAccess = GTZC_FUNCTION_INACTIVE;

    if( ( GTZC_FUNCTION_ACTIVE == GTZC_SECURE_STATE_BUILD ) &&
        ( GTZC_FUNCTION_ACTIVE == gtzc_Instance.TzActive  )    )
    {
        secureAccess = GTZC_FUNCTION_ACTIVE;
    }
    else
    {
        /* Nonsecure build or TrustZone disabled, the secure registers are not accessible */
        secureAccess = GTZC_FUNCTION_INACTIVE;
    }

    return ( secureAccess );
}


/**
 * \brief Checks that the module is initialized
 *
 * \return GTZC_REQUEST_OK when \ref Gtzc_Init succeeded, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Check_Initialized( void )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( GTZC_FUNCTION_ACTIVE == gtzc_Instance.Initialized )
    {
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* Module not initialized, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Checks the items of a peripheral attribute request (no register is accessed)
 *
 * \param periph    [in] : Peripheral.
 * \param security  [in] : Required security attribute.
 * \param privilege [in] : Required privilege attribute.
 *
 * \return GTZC_REQUEST_OK when every item is a valid list item, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Check_PeriphItem( gtzc_Periph_t periph,
                                                      gtzc_Security_t security,
                                                      gtzc_Privilege_t privilege )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( ( GTZC_PERIPH_CNT >  periph    ) &&
        ( GTZC_SECURE     >= security  ) &&
        ( GTZC_PRIVILEGED >= privilege )    )
    {
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* Invalid item, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the attributes of a peripheral
 *
 * \param regIdx    [in]  : Register group of the peripheral.
 * \param bitMask   [in]  : Bit mask of the peripheral.
 * \param attribute [out] : Security and privilege attribute of the peripheral (a line without the security
 *                          configuration reports the nonsecure attribute).
 */
static void GtzcPriv_Read_PeriphAttr( gtzc_RegIdx_t regIdx, uint32_t bitMask, gtzc_Attribute_t * const attribute )
{
    uint32_t privBit = Gtzc_Get_RegBit( GTZC_REG_TZSC_PRIVCFGR, GTZC_REG_NO_INST, regIdx, bitMask );

    attribute->Security = GTZC_NON_SECURE;
#if defined(GTZC_TZIC1)
    uint32_t secBit = Gtzc_Get_RegBit( GTZC_REG_TZSC_SECCFGR, GTZC_REG_NO_INST, regIdx, bitMask );

    if( GTZC_REG_NO_BITS != secBit )
    {
        attribute->Security = GTZC_SECURE;
    }
    else
    {
        /* Nonsecure peripheral, no action required */
    }
#endif /* GTZC_TZIC1 */

    if( GTZC_REG_NO_BITS != privBit )
    {
        attribute->Privilege = GTZC_PRIVILEGED;
    }
    else
    {
        attribute->Privilege = GTZC_UNPRIVILEGED;
    }
}


/**
 * \brief Checks that a peripheral attribute request can be done (the registers are only read)
 *
 * A change of the security attribute needs the secure access.
 *
 * \param periph    [in] : Peripheral.
 * \param security  [in] : Required security attribute.
 * \param privilege [in] : Required privilege attribute.
 *
 * \return GTZC_REQUEST_OK when the request can be done, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Check_PeriphRequest( gtzc_Periph_t periph,
                                                         gtzc_Security_t security,
                                                         gtzc_Privilege_t privilege )
{
    gtzc_RequestState_t  retState     = GtzcPriv_Check_PeriphItem( periph, security, privilege );
    gtzc_RegIdx_t        regIdx       = 0u;
    uint32_t             bitMask      = GTZC_REG_NO_BITS;
    gtzc_Attribute_t     current;
    gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

    if( GTZC_REQUEST_OK == retState )
    {
        retState = Gtzc_Get_PeriphBit( periph, &regIdx, &bitMask );
    }
    else
    {
        /* Invalid request, no action required */
    }

    if( GTZC_REQUEST_OK == retState )
    {
        GtzcPriv_Read_PeriphAttr( regIdx, bitMask, &current );

        if( ( security != current.Security        ) &&
            ( GTZC_FUNCTION_INACTIVE == secureAccess )    )
        {
            /* The security attribute can not be written from this state */
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The request can be done, no action required */
        }
    }
    else
    {
        /* Invalid request, no action required */
    }

    return ( retState );
}


/**
 * \brief Writes the attributes of a peripheral and verifies them by reading them back
 *
 * The security attribute is written only with the secure access, otherwise it is only compared (the
 * request was already checked by \ref GtzcPriv_Check_PeriphRequest).
 *
 * \param periph    [in] : Peripheral.
 * \param security  [in] : Required security attribute.
 * \param privilege [in] : Required privilege attribute.
 *
 * \return GTZC_REQUEST_OK when the read-back attributes are the required ones (a locked configuration
 *         ignores the write), GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Write_PeriphAttr( gtzc_Periph_t periph,
                                                      gtzc_Security_t security,
                                                      gtzc_Privilege_t privilege )
{
    gtzc_RequestState_t  retState     = GTZC_REQUEST_ERROR;
    gtzc_RegIdx_t        regIdx       = 0u;
    uint32_t             bitMask      = GTZC_REG_NO_BITS;
    gtzc_Attribute_t     readBack;
    gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

    retState = Gtzc_Get_PeriphBit( periph, &regIdx, &bitMask );

    if( GTZC_REQUEST_OK == retState )
    {
#if defined(GTZC_TZIC1)
        if( GTZC_FUNCTION_ACTIVE == secureAccess )
        {
            if( GTZC_SECURE == security )
            {
                Gtzc_Set_RegBit( GTZC_REG_TZSC_SECCFGR, GTZC_REG_NO_INST, regIdx, bitMask );
            }
            else
            {
                Gtzc_Reset_RegBit( GTZC_REG_TZSC_SECCFGR, GTZC_REG_NO_INST, regIdx, bitMask );
            }
        }
        else
        {
            /* The security attribute can not be written, it was compared by the request check */
        }
#else
        (void)secureAccess;
#endif /* GTZC_TZIC1 */

        if( GTZC_PRIVILEGED == privilege )
        {
            Gtzc_Set_RegBit( GTZC_REG_TZSC_PRIVCFGR, GTZC_REG_NO_INST, regIdx, bitMask );
        }
        else
        {
            Gtzc_Reset_RegBit( GTZC_REG_TZSC_PRIVCFGR, GTZC_REG_NO_INST, regIdx, bitMask );
        }

        GtzcPriv_Read_PeriphAttr( regIdx, bitMask, &readBack );

        if( ( security  == readBack.Security  ) &&
            ( privilege == readBack.Privilege )    )
        {
            retState = GTZC_REQUEST_OK;
        }
        else
        {
            /* The write was ignored (locked configuration), the attributes differ */
            retState = GTZC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Invalid peripheral, no action required */
    }

    return ( retState );
}


/**
 * \brief Checks that a list pointer and the item count of the list match
 *
 * \param list    [in] : List (may be GTZC_NULL_PTR for an empty list).
 * \param listCnt [in] : Number of the items of the list.
 *
 * \return GTZC_REQUEST_OK when the list is empty or has a pointer, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Check_List( const void * const list, gtzc_ListCnt_t listCnt )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( ( GTZC_NULL_PTR != list ) ||
        ( 0u            == listCnt )    )
    {
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* Items are announced but no list is given, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Checks the configuration of \ref Gtzc_Init (no register is accessed)
 *
 * \param gtzcConfig [in] : Pointer to the configuration structure.
 *
 * \return GTZC_REQUEST_OK when every list item is valid, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Check_Config( const gtzc_Config_t * const gtzcConfig )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( GTZC_FUNCTION_ACTIVE >= gtzcConfig->ConfigLock )
    {
        retState = GtzcPriv_Check_List( gtzcConfig->PeriphList, gtzcConfig->PeriphListCnt );
    }
    else
    {
        /* Invalid lock request, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->PeriphListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Check_PeriphItem( gtzcConfig->PeriphList[ idx ].Periph,
                                              gtzcConfig->PeriphList[ idx ].Security,
                                              gtzcConfig->PeriphList[ idx ].Privilege );
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Check_List( gtzcConfig->SramList, gtzcConfig->SramListCnt );
    }
    else
    {
        /* Invalid configuration, no action required */
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->SramListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Check_SramItem( gtzcConfig->SramList[ idx ].Sram,
                                            gtzcConfig->SramList[ idx ].Security,
                                            gtzcConfig->SramList[ idx ].Privilege );
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Check_List( gtzcConfig->RegionList, gtzcConfig->RegionListCnt );
    }
    else
    {
        /* Invalid configuration, no action required */
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->RegionListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Check_RegionItem( gtzcConfig->RegionList[ idx ].Region,
                                              &gtzcConfig->RegionList[ idx ].Config );
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Check_List( gtzcConfig->IllegalAccessList, gtzcConfig->IllegalAccessListCnt );
    }
    else
    {
        /* Invalid configuration, no action required */
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->IllegalAccessListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        gtzc_RegIdx_t regIdx  = 0u;
        uint32_t      bitMask = GTZC_REG_NO_BITS;

        /* An invalid source (every source on the line without the TZIC) is not found in the bit map */
        retState = Gtzc_Get_SourceBit( gtzcConfig->IllegalAccessList[ idx ], &regIdx, &bitMask );
    }

    return ( retState );
}


/**
 * \brief Reads the TrustZone state from the Flash module and enables the clock of the controller
 *
 * \return GTZC_REQUEST_OK when the module is started (initialized flag set), GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Start( void )
{
    gtzc_RequestState_t    retState   = GTZC_REQUEST_ERROR;
    flash_TrustZoneState_t tzState;
    flash_RequestState_t   flashState = Flash_Get_TrustZoneState( &tzState );
    rcc_RequestState_t     rccState   = RCC_REQUEST_ERROR;

    if( FLASH_REQUEST_OK == flashState )
    {
        rccState = Rcc_Set_PeriphActive( RCC_PERIPH_GTZC1 );
    }
    else
    {
        /* The TrustZone state is not available (Flash module not initialized), no action required */
    }

    if( RCC_REQUEST_OK == rccState )
    {
        if( FLASH_FUNCTION_ACTIVE == tzState.TzState )
        {
            gtzc_Instance.TzActive = GTZC_FUNCTION_ACTIVE;
        }
        else
        {
            gtzc_Instance.TzActive = GTZC_FUNCTION_INACTIVE;
        }

        gtzc_Instance.Initialized = GTZC_FUNCTION_ACTIVE;
        retState                  = GTZC_REQUEST_OK;
    }
    else
    {
        /* The clock is not enabled, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Checks that every item of the configuration can be applied (the registers are only read)
 *
 * \param gtzcConfig [in] : Pointer to the (already checked) configuration structure.
 *
 * \return GTZC_REQUEST_OK when the configuration can be applied, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Check_Requests( const gtzc_Config_t * const gtzcConfig )
{
    gtzc_RequestState_t  retState   = GTZC_REQUEST_OK;
    gtzc_FunctionState_t tzicNeeded = GTZC_FUNCTION_INACTIVE;

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->PeriphListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Check_PeriphRequest( gtzcConfig->PeriphList[ idx ].Periph,
                                                 gtzcConfig->PeriphList[ idx ].Security,
                                                 gtzcConfig->PeriphList[ idx ].Privilege );
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->SramListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Apply_SramRange( &gtzcConfig->SramList[ idx ], GTZC_FUNCTION_INACTIVE );
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->RegionListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Apply_Region( gtzcConfig->RegionList[ idx ].Region,
                                          &gtzcConfig->RegionList[ idx ].Config,
                                          GTZC_FUNCTION_INACTIVE );
    }

    if( ( 0u              < gtzcConfig->IllegalAccessListCnt   ) ||
        ( GTZC_NULL_PTR   != gtzcConfig->IllegalAccessCallback )    )
    {
        tzicNeeded = GTZC_FUNCTION_ACTIVE;
    }
    else
    {
        /* No illegal access source and no callback requested, no action required */
    }

    if( ( GTZC_REQUEST_OK      == retState   ) &&
        ( GTZC_FUNCTION_ACTIVE == tzicNeeded )    )
    {
        retState = GtzcPriv_Check_Tzic();
    }
    else
    {
        /* The TZIC is not needed or the configuration is impossible, no action required */
    }

    return ( retState );
}


/**
 * \brief Applies the lists of the configuration
 *
 * \param gtzcConfig [in] : Pointer to the (already checked) configuration structure.
 *
 * \return GTZC_REQUEST_OK when every item was applied and verified, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Apply_Config( const gtzc_Config_t * const gtzcConfig )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_OK;

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->PeriphListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Write_PeriphAttr( gtzcConfig->PeriphList[ idx ].Periph,
                                              gtzcConfig->PeriphList[ idx ].Security,
                                              gtzcConfig->PeriphList[ idx ].Privilege );
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->SramListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Apply_SramRange( &gtzcConfig->SramList[ idx ], GTZC_FUNCTION_ACTIVE );
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->RegionListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Apply_Region( gtzcConfig->RegionList[ idx ].Region,
                                          &gtzcConfig->RegionList[ idx ].Config,
                                          GTZC_FUNCTION_ACTIVE );
    }

    for( gtzc_ListCnt_t idx = 0u;
         ( gtzcConfig->IllegalAccessListCnt > idx ) &&
         ( GTZC_REQUEST_OK == retState );
         idx++ )
    {
        retState = GtzcPriv_Set_IllegalEnable( gtzcConfig->IllegalAccessList[ idx ], GTZC_FUNCTION_ACTIVE );
    }

    if( ( GTZC_REQUEST_OK == retState ) &&
        ( GTZC_NULL_PTR != gtzcConfig->IllegalAccessCallback ) )
    {
        gtzc_Instance.Callback = gtzcConfig->IllegalAccessCallback;
#if defined(GTZC_TZIC1)
        gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

        if( ( GTZC_FUNCTION_ACTIVE      == secureAccess                ) &&
            ( GTZC_IRQ_PRIORITY_POLLED  != gtzcConfig->IrqPriority     )    )
        {
            nvic_RequestState_t nvicState = Nvic_Set_PeriphIrq_Handler( NVIC_PERIPH_IRQ_GTZC, Gtzc_Isr );

            if( NVIC_REQUEST_OK == nvicState )
            {
                nvicState = Nvic_Set_PeriphIrq_Prio( NVIC_PERIPH_IRQ_GTZC, gtzcConfig->IrqPriority );
            }
            else
            {
                /* The handler is not registered, no action required */
            }

            if( NVIC_REQUEST_OK == nvicState )
            {
                nvicState = Nvic_Set_PeriphIrq_Active( NVIC_PERIPH_IRQ_GTZC );
            }
            else
            {
                /* The priority is not set, no action required */
            }

            if( NVIC_REQUEST_OK == nvicState )
            {
                gtzc_Instance.IrqActive = GTZC_FUNCTION_ACTIVE;
            }
            else
            {
                retState = GTZC_REQUEST_ERROR;
            }
        }
        else
        {
            /* Polled mode requested, the callback is called by Gtzc_Task only */
        }
#endif /* GTZC_TZIC1 */
    }
    else
    {
        /* No callback requested, no action required */
    }

    return ( retState );
}


#if defined(GTZC_TZIC1)
/**
 * \brief Gets the mask of the super-block lock bits of an SRAM (one bit per existing super-block)
 *
 * \param sram [in] : SRAM.
 *
 * \return Mask with one bit set for every super-block of the SRAM.
 */
static uint32_t GtzcPriv_Get_SuperMask( gtzc_Sram_t sram )
{
    gtzc_Cnt_t blockCnt  = ( gtzc_SramWindow[ sram ].Size / gtzc_SramWindow[ sram ].Granule );
    gtzc_Cnt_t superCnt  = ( ( ( blockCnt + GTZC_SUPERBLOCK_BLOCK_CNT ) - 1u ) / GTZC_SUPERBLOCK_BLOCK_CNT );
    uint32_t   superMask = GTZC_REG_ALL_BITS;

    if( GTZC_SUPERBLOCK_BLOCK_CNT > superCnt )
    {
        superMask = ( ( 1u << superCnt ) - 1u );
    }
    else
    {
        /* Every super-block register exists, the mask has all bits set */
        superMask = GTZC_REG_ALL_BITS;
    }

    return ( superMask );
}
#endif /* GTZC_TZIC1 */


/**
 * \brief Converts an address to the offset inside a memory window
 *
 * \param window  [in]  : Memory window.
 * \param address [in]  : Address in the nonsecure or in the secure alias of the window.
 * \param offset  [out] : Offset of the address from the start of the window.
 *
 * \return GTZC_REQUEST_OK when the address is inside the window, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Get_WindowOffset( const gtzc_MemWindow_t * const window,
                                                      gtzc_Address_t address,
                                                      gtzc_Size_t * const offset )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( ( window->BaseNs <= address                       ) &&
        ( window->Size    > ( address - window->BaseNs ) ) )
    {
        *offset  = ( address - window->BaseNs );
        retState = GTZC_REQUEST_OK;
    }
    else if( ( window->BaseS <= address                      ) &&
             ( window->Size   > ( address - window->BaseS ) )    )
    {
        *offset  = ( address - window->BaseS );
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* The address is outside of the window, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Calculates the units (blocks, granules) of a window which lie completely inside a range
 *
 * The range is rounded inwards (never wider than requested).
 *
 * \param window       [in]  : Memory window.
 * \param startAddress [in]  : First address of the range.
 * \param size         [in]  : Size of the range in bytes.
 * \param firstUnit    [out] : Index of the first unit inside the range.
 * \param unitCnt      [out] : Number of the units inside the range.
 *
 * \return GTZC_REQUEST_OK when the range is inside the window and holds at least one unit,
 *         GTZC_REQUEST_ERROR otherwise (the range is empty after the rounding).
 */
static gtzc_RequestState_t GtzcPriv_Calc_Range( const gtzc_MemWindow_t * const window,
                                                gtzc_Address_t startAddress,
                                                gtzc_Size_t size,
                                                gtzc_Cnt_t * const firstUnit,
                                                gtzc_Cnt_t * const unitCnt )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;
    gtzc_Size_t         offset   = 0u;

    retState = GtzcPriv_Get_WindowOffset( window, startAddress, &offset );

    if( ( GTZC_REQUEST_OK == retState        ) &&
        ( 0u              <  size            ) &&
        ( window->Size    >= ( offset + size ) )    )
    {
        gtzc_Cnt_t first = ( ( offset + window->Granule ) - 1u ) / window->Granule;
        gtzc_Cnt_t end   = ( offset + size ) / window->Granule;

        if( end > first )
        {
            *firstUnit = first;
            *unitCnt   = ( end - first );
            retState   = GTZC_REQUEST_OK;
        }
        else
        {
            /* The range holds no complete unit, no action required */
            retState = GTZC_REQUEST_ERROR;
        }
    }
    else
    {
        /* The range is empty or exceeds the window, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Checks the items of an SRAM attribute request (no register is accessed)
 *
 * \param sram      [in] : SRAM.
 * \param security  [in] : Required security attribute.
 * \param privilege [in] : Required privilege attribute.
 *
 * \return GTZC_REQUEST_OK when every item is a valid list item, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Check_SramItem( gtzc_Sram_t sram,
                                                    gtzc_Security_t security,
                                                    gtzc_Privilege_t privilege )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( ( GTZC_SRAM_CNT   >  sram      ) &&
        ( GTZC_SECURE     >= security  ) &&
        ( GTZC_PRIVILEGED >= privilege )    )
    {
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* Invalid item, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets the attributes of consecutive blocks of an SRAM, one super-block register at a time
 *
 * Without the apply flag the registers are only read: the request is checked (a change of the security
 * attribute needs the secure access, a locked super-block can not be changed). With the apply flag the
 * registers are written and verified by reading them back.
 *
 * \param sram       [in] : SRAM.
 * \param firstBlock [in] : Index of the first block.
 * \param blockCnt   [in] : Number of the blocks.
 * \param security   [in] : Required security attribute.
 * \param privilege  [in] : Required privilege attribute.
 * \param apply      [in] : Active: write the registers, inactive: only check the request.
 *
 * \return GTZC_REQUEST_OK when the request is possible (applied and verified), GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Apply_SramBlocks( gtzc_Sram_t sram,
                                                      gtzc_Cnt_t firstBlock,
                                                      gtzc_Cnt_t blockCnt,
                                                      gtzc_Security_t security,
                                                      gtzc_Privilege_t privilege,
                                                      gtzc_FunctionState_t apply )
{
    gtzc_RequestState_t  retState     = GTZC_REQUEST_OK;
    gtzc_Cnt_t           endBlock     = ( firstBlock + blockCnt );
    gtzc_Cnt_t           firstSuper   = ( firstBlock / GTZC_SUPERBLOCK_BLOCK_CNT );
    gtzc_Cnt_t           lastSuper    = ( ( endBlock - 1u ) / GTZC_SUPERBLOCK_BLOCK_CNT );
    gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

    for( gtzc_Cnt_t super = firstSuper;
         ( lastSuper >= super ) &&
         ( GTZC_REQUEST_OK == retState );
         super++ )
    {
        gtzc_Cnt_t superStart = ( super * GTZC_SUPERBLOCK_BLOCK_CNT );
        gtzc_Cnt_t low        = firstBlock;
        gtzc_Cnt_t high       = endBlock;
        uint32_t   mask       = GTZC_REG_ALL_BITS;
        uint32_t   secWord    = GTZC_REG_NO_BITS;
        uint32_t   newSec     = GTZC_REG_NO_BITS;
        uint32_t   privWord   = Gtzc_Get_RegVal( GTZC_REG_MPCBB_PRIVCFGR, sram, super, GTZC_REG_ALL_BITS );
        uint32_t   newPriv    = GTZC_REG_NO_BITS;

        if( superStart > low )
        {
            low = superStart;
        }
        else
        {
            /* The range starts inside this super-block, no action required */
        }

        if( ( superStart + GTZC_SUPERBLOCK_BLOCK_CNT ) < high )
        {
            high = ( superStart + GTZC_SUPERBLOCK_BLOCK_CNT );
        }
        else
        {
            /* The range ends inside this super-block, no action required */
        }

        if( GTZC_SUPERBLOCK_BLOCK_CNT > ( high - low ) )
        {
            mask = ( ( ( 1u << ( high - low ) ) - 1u ) << ( low - superStart ) );
        }
        else
        {
            /* The range covers the whole super-block, the mask has all bits set */
            mask = GTZC_REG_ALL_BITS;
        }

#if defined(GTZC_TZIC1)
        secWord = Gtzc_Get_RegVal( GTZC_REG_MPCBB_SECCFGR, sram, super, GTZC_REG_ALL_BITS );
#endif /* GTZC_TZIC1 */

        if( GTZC_SECURE == security )
        {
            newSec = ( secWord | mask );
        }
        else
        {
            newSec = ( secWord & ~mask );
        }

        if( GTZC_PRIVILEGED == privilege )
        {
            newPriv = ( privWord | mask );
        }
        else
        {
            newPriv = ( privWord & ~mask );
        }

        if( ( newSec != secWord ) &&
            ( GTZC_FUNCTION_INACTIVE == secureAccess ) )
        {
            /* The security attribute can not be written from this state */
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The security attribute can be written or does not change, no action required */
        }

#if defined(GTZC_TZIC1)
        gtzc_FunctionState_t changed = GTZC_FUNCTION_INACTIVE;

        if( ( newSec  != secWord  ) ||
            ( newPriv != privWord )    )
        {
            changed = GTZC_FUNCTION_ACTIVE;
        }
        else
        {
            /* The attributes of the super-block do not change, no action required */
        }

        if( ( GTZC_FUNCTION_ACTIVE == secureAccess ) &&
            ( GTZC_FUNCTION_ACTIVE == changed      )    )
        {
            uint32_t lockBit = Gtzc_Get_RegBit( GTZC_REG_MPCBB_CFGLOCK, sram, GTZC_REG_NO_IDX, ( 1u << super ) );

            if( GTZC_REG_NO_BITS != lockBit )
            {
                /* The super-block is locked until the next reset */
                retState = GTZC_REQUEST_ERROR;
            }
            else
            {
                /* The super-block is not locked, no action required */
            }
        }
        else
        {
            /* Nothing to lock-check, no action required */
        }
#endif /* GTZC_TZIC1 */

        if( ( GTZC_REQUEST_OK     == retState ) &&
            ( GTZC_FUNCTION_ACTIVE == apply    )    )
        {
#if defined(GTZC_TZIC1)
            if( GTZC_FUNCTION_ACTIVE == secureAccess )
            {
                Gtzc_Write_RegVal( GTZC_REG_MPCBB_SECCFGR, sram, super, newSec );
            }
            else
            {
                /* The security attributes are not written, they did not change */
            }
#endif /* GTZC_TZIC1 */

            Gtzc_Write_RegVal( GTZC_REG_MPCBB_PRIVCFGR, sram, super, newPriv );

            privWord = Gtzc_Get_RegVal( GTZC_REG_MPCBB_PRIVCFGR, sram, super, GTZC_REG_ALL_BITS );
#if defined(GTZC_TZIC1)
            secWord  = Gtzc_Get_RegVal( GTZC_REG_MPCBB_SECCFGR, sram, super, GTZC_REG_ALL_BITS );
#endif /* GTZC_TZIC1 */

            if( ( privWord != newPriv ) ||
                ( secWord  != newSec  )    )
            {
                /* The write was ignored (locked configuration), the read-back differs */
                retState = GTZC_REQUEST_ERROR;
            }
            else
            {
                /* The attributes are verified, no action required */
            }
        }
        else
        {
            /* Only the check was requested or the request is impossible, no action required */
        }
    }

    return ( retState );
}


/**
 * \brief Sets (or checks) the attributes of a range of an SRAM
 *
 * \param sramRange [in] : SRAM, range and attributes.
 * \param apply     [in] : Active: write the registers, inactive: only check the request.
 *
 * \return GTZC_REQUEST_OK when the request is possible (applied and verified), GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Apply_SramRange( const gtzc_SramRange_t * const sramRange,
                                                     gtzc_FunctionState_t apply )
{
    gtzc_RequestState_t retState   = GtzcPriv_Check_SramItem( sramRange->Sram,
                                                              sramRange->Security,
                                                              sramRange->Privilege );
    gtzc_Cnt_t          firstBlock = 0u;
    gtzc_Cnt_t          blockCnt   = 0u;

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Calc_Range( &gtzc_SramWindow[ sramRange->Sram ],
                                        sramRange->StartAddress,
                                        sramRange->Size,
                                        &firstBlock,
                                        &blockCnt );
    }
    else
    {
        /* Invalid request, no action required */
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Apply_SramBlocks( sramRange->Sram,
                                              firstBlock,
                                              blockCnt,
                                              sramRange->Security,
                                              sramRange->Privilege,
                                              apply );
    }
    else
    {
        /* Invalid range, no action required */
    }

    return ( retState );
}


/**
 * \brief Checks the items of a watermark region request (no register is accessed)
 *
 * \param region       [in] : Watermark region.
 * \param regionConfig [in] : Region configuration.
 *
 * \return GTZC_REQUEST_OK when every item is a valid list item, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Check_RegionItem( gtzc_Region_t region,
                                                      const gtzc_RegionConfig_t * const regionConfig )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( ( GTZC_REGION_CNT      >  region                    ) &&
        ( GTZC_NULL_PTR        != regionConfig              ) &&
        ( GTZC_FUNCTION_ACTIVE >= regionConfig->State       ) &&
        ( GTZC_SECURE          >= regionConfig->Security    ) &&
        ( GTZC_PRIVILEGED      >= regionConfig->Privilege   )    )
    {
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* Invalid item, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets (or checks) a watermark region
 *
 * The subregion is disabled while its range is rewritten. The range must lie inside the memory window,
 * is rounded inwards to the granularity, must not be empty and must not overlap the other subregion of the
 * same memory. Every register of the controller of the region needs the secure access (on the line with
 * the TrustZone). The registers are verified by reading them back.
 *
 * \param region       [in] : Watermark region.
 * \param regionConfig [in] : Region configuration.
 * \param apply        [in] : Active: write the registers, inactive: only check the request.
 *
 * \return GTZC_REQUEST_OK when the request is possible (applied and verified), GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Apply_Region( gtzc_Region_t region,
                                                  const gtzc_RegionConfig_t * const regionConfig,
                                                  gtzc_FunctionState_t apply )
{
    gtzc_RequestState_t  retState     = GtzcPriv_Check_RegionItem( region, regionConfig );
    gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();
    gtzc_Cnt_t           firstUnit    = 0u;
    gtzc_Cnt_t           unitCnt      = 0u;
    uint32_t             cfgValue     = GTZC_REG_NO_BITS;
    uint32_t             cfgMask      = ( GTZC_TZSC_MPCWM_CFGR_SREN_Msk | GTZC_TZSC_MPCWM_CFGR_PRIV_Msk );
    uint32_t             rValue       = GTZC_REG_NO_BITS;

#if defined(GTZC_TZIC1)
    cfgMask |= GTZC_TZSC_MPCWM_CFGR_SEC_Msk;

    if( GTZC_FUNCTION_ACTIVE != secureAccess )
    {
        /* The registers of the watermark controller need the secure access */
        retState = GTZC_REQUEST_ERROR;
    }
    else
    {
        /* The secure access is available, no action required */
    }
#else
    (void)secureAccess;
    if( ( GTZC_REQUEST_OK == retState             ) &&
        ( GTZC_NON_SECURE != regionConfig->Security ) )
    {
        /* The privilege controller has no security attribute */
        retState = GTZC_REQUEST_ERROR;
    }
    else
    {
        /* The attributes can be written, no action required */
    }
#endif /* GTZC_TZIC1 */

    if( ( GTZC_REQUEST_OK      == retState                ) &&
        ( GTZC_FUNCTION_ACTIVE == regionConfig->State     )    )
    {
        retState = GtzcPriv_Calc_Range( &gtzc_RegionWindow[ region ],
                                        regionConfig->StartAddress,
                                        regionConfig->Size,
                                        &firstUnit,
                                        &unitCnt );

        if( GTZC_REQUEST_OK == retState )
        {
            gtzc_Region_t sibling = gtzc_RegionSibling[ region ];

            if( GTZC_REGION_NO_SIBLING > sibling )
            {
                uint32_t siblingCfg = Gtzc_Get_RegBit( GTZC_REG_TZSC_MPCWM_CFGR,
                                                       sibling,
                                                       GTZC_REG_NO_IDX,
                                                       GTZC_TZSC_MPCWM_CFGR_SREN_Msk );
                uint32_t siblingR   = Gtzc_Get_RegVal( GTZC_REG_TZSC_MPCWM_R,
                                                       sibling,
                                                       GTZC_REG_NO_IDX,
                                                       GTZC_REG_ALL_BITS );
                gtzc_Cnt_t siblingFirst = ( ( siblingR & GTZC_TZSC_MPCWMR_SUBZ_START_Msk ) >>
                                              GTZC_TZSC_MPCWMR_SUBZ_START_Pos );
                gtzc_Cnt_t siblingCnt   = ( ( siblingR & GTZC_TZSC_MPCWMR_SUBZ_LENGTH_Msk ) >>
                                              GTZC_TZSC_MPCWMR_SUBZ_LENGTH_Pos );

                if( ( GTZC_REG_NO_BITS != siblingCfg                       ) &&
                    ( firstUnit         < ( siblingFirst + siblingCnt )    ) &&
                    ( siblingFirst      < ( firstUnit + unitCnt )          )    )
                {
                    /* The subregion overlaps the other subregion of the same memory */
                    retState = GTZC_REQUEST_ERROR;
                }
                else
                {
                    /* The subregions do not overlap, no action required */
                }
            }
            else
            {
                /* The memory has a single subregion, no action required */
            }
        }
        else
        {
            /* Invalid range, no action required */
        }

        rValue   = ( ( unitCnt   << GTZC_TZSC_MPCWMR_SUBZ_LENGTH_Pos ) |
                     ( firstUnit << GTZC_TZSC_MPCWMR_SUBZ_START_Pos  )   );
        cfgValue = GTZC_TZSC_MPCWM_CFGR_SREN_Msk;
    }
    else
    {
        /* The subregion is disabled or the request is invalid, no range to check */
    }

    if( ( GTZC_REQUEST_OK == retState ) &&
        ( GTZC_FUNCTION_ACTIVE == apply ) )
    {
        uint32_t rReadBack   = GTZC_REG_NO_BITS;
        uint32_t cfgReadBack = GTZC_REG_NO_BITS;

        if( GTZC_PRIVILEGED == regionConfig->Privilege )
        {
            cfgValue |= GTZC_TZSC_MPCWM_CFGR_PRIV_Msk;
        }
        else
        {
            /* Unprivileged region, the privilege bit stays cleared */
        }
#if defined(GTZC_TZIC1)
        if( GTZC_SECURE == regionConfig->Security )
        {
            cfgValue |= GTZC_TZSC_MPCWM_CFGR_SEC_Msk;
        }
        else
        {
            /* Nonsecure region, the security bit stays cleared */
        }
#endif /* GTZC_TZIC1 */

        Gtzc_Reset_RegBit( GTZC_REG_TZSC_MPCWM_CFGR, region, GTZC_REG_NO_IDX, GTZC_TZSC_MPCWM_CFGR_SREN_Msk );

        if( GTZC_FUNCTION_ACTIVE == regionConfig->State )
        {
            Gtzc_Write_RegVal( GTZC_REG_TZSC_MPCWM_R, region, GTZC_REG_NO_IDX, rValue );
        }
        else
        {
            /* The subregion stays disabled, the range registers are not touched */
        }

        Gtzc_Set_RegVal( GTZC_REG_TZSC_MPCWM_CFGR, region, GTZC_REG_NO_IDX, cfgMask, cfgValue );

        rReadBack   = Gtzc_Get_RegVal( GTZC_REG_TZSC_MPCWM_R, region, GTZC_REG_NO_IDX, GTZC_REG_ALL_BITS );
        cfgReadBack = Gtzc_Get_RegVal( GTZC_REG_TZSC_MPCWM_CFGR, region, GTZC_REG_NO_IDX, cfgMask );

        if( cfgReadBack != cfgValue )
        {
            /* The write was ignored (locked subregion), the read-back differs */
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The configuration register is verified, no action required */
        }

        if( ( GTZC_FUNCTION_ACTIVE == regionConfig->State ) &&
            ( rReadBack            != rValue              )    )
        {
            /* The write was ignored (locked subregion), the read-back differs */
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The range register is verified or the subregion is disabled, no action required */
        }
    }
    else
    {
        /* Only the check was requested or the request is impossible, no action required */
    }

    return ( retState );
}


/**
 * \brief Checks that the illegal access controller can be accessed
 *
 * \return GTZC_REQUEST_OK when the secure access is available, GTZC_REQUEST_ERROR otherwise (also on the
 *         line without the TZIC).
 */
static gtzc_RequestState_t GtzcPriv_Check_Tzic( void )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

#if defined(GTZC_TZIC1)
    gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

    if( GTZC_FUNCTION_ACTIVE == secureAccess )
    {
        retState = GTZC_REQUEST_OK;
    }
    else
    {
        /* The TZIC is accessible with secure transactions only, no action required */
        retState = GTZC_REQUEST_ERROR;
    }
#else
    /* No illegal access controller on the device line */
    retState = GTZC_REQUEST_ERROR;
#endif /* GTZC_TZIC1 */

    return ( retState );
}


/**
 * \brief Enables or disables the illegal access report of a source and verifies it by reading it back
 *
 * \param source [in] : Illegal access source.
 * \param enable [in] : Active: enable the report, inactive: disable it.
 *
 * \return GTZC_REQUEST_OK when the interrupt enable bit has the required value, GTZC_REQUEST_ERROR otherwise.
 */
static gtzc_RequestState_t GtzcPriv_Set_IllegalEnable( gtzc_IllegalSource_t source, gtzc_FunctionState_t enable )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Tzic();
    gtzc_RegIdx_t       regIdx   = 0u;
    uint32_t            bitMask  = GTZC_REG_NO_BITS;

    if( GTZC_REQUEST_OK == retState )
    {
        retState = Gtzc_Get_SourceBit( source, &regIdx, &bitMask );
    }
    else
    {
        /* No access to the TZIC, no action required */
    }

#if defined(GTZC_TZIC1)
    if( GTZC_REQUEST_OK == retState )
    {
        uint32_t readBack = GTZC_REG_NO_BITS;

        if( GTZC_FUNCTION_ACTIVE == enable )
        {
            Gtzc_Set_RegBit( GTZC_REG_TZIC_IER, GTZC_REG_NO_INST, regIdx, bitMask );
        }
        else
        {
            Gtzc_Reset_RegBit( GTZC_REG_TZIC_IER, GTZC_REG_NO_INST, regIdx, bitMask );
        }

        readBack = Gtzc_Get_RegBit( GTZC_REG_TZIC_IER, GTZC_REG_NO_INST, regIdx, bitMask );

        if( ( GTZC_FUNCTION_ACTIVE == enable       ) &&
            ( GTZC_REG_NO_BITS     == readBack     )    )
        {
            /* The enable bit did not take the value, no action required */
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The enable bit is verified, no action required */
        }

        if( ( GTZC_FUNCTION_INACTIVE == enable       ) &&
            ( GTZC_REG_NO_BITS       != readBack     )    )
        {
            /* The enable bit did not take the value, no action required */
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The disable is verified, no action required */
        }
    }
    else
    {
        /* Invalid source or no access, no action required */
    }
#else
    (void)enable;
#endif /* GTZC_TZIC1 */

    return ( retState );
}


/**
 * \brief Reports the pending illegal access events
 *
 * Reads the status of every source, clears the flags and then calls the callback of the configuration for
 * every source which had a flag set.
 */
static void GtzcPriv_Handle_IllegalAccess( void )
{
#if defined(GTZC_TZIC1)
    uint32_t                       status[ GTZC_REG_GROUP_CNT ];
    uint32_t                       pending = GTZC_REG_NO_BITS;
    gtzc_IllegalAccessCallback_t * callback = gtzc_Instance.Callback;

    for( gtzc_RegIdx_t group = 0u; ( GTZC_REG_GROUP_CNT > group ); group++ )
    {
        status[ group ] = Gtzc_Get_RegVal( GTZC_REG_TZIC_SR, GTZC_REG_NO_INST, group, GTZC_REG_ALL_BITS );
        pending        |= status[ group ];

        if( GTZC_REG_NO_BITS != status[ group ] )
        {
            Gtzc_Write_RegVal( GTZC_REG_TZIC_FCR, GTZC_REG_NO_INST, group, status[ group ] );
        }
        else
        {
            /* No flag in this group, no action required */
        }
    }

    if( ( GTZC_REG_NO_BITS   != pending  ) &&
        ( GTZC_NULL_PTR      != callback )    )
    {
        for( uint32_t idx = 0u; ( GTZC_SOURCE_CNT > idx ); idx++ )
        {
            gtzc_RegIdx_t       regIdx   = 0u;
            uint32_t            bitMask  = GTZC_REG_NO_BITS;
            gtzc_RequestState_t bitState = Gtzc_Get_SourceBit( (gtzc_IllegalSource_t)idx, &regIdx, &bitMask );

            if( ( GTZC_REQUEST_OK    == bitState                    ) &&
                ( GTZC_REG_NO_BITS   != ( status[ regIdx ] & bitMask ) )    )
            {
                callback( (gtzc_IllegalSource_t)idx );
            }
            else
            {
                /* No flag of this source, no action required */
            }
        }
    }
    else
    {
        /* No event or no callback, no action required */
    }
#else
    /* No illegal access controller on the device line */
    return;
#endif /* GTZC_TZIC1 */
}


#if defined(GTZC_TZIC1)
/**
 * \brief Interrupt handler of the illegal access interrupt (registered in the Nvic module by \ref Gtzc_Init)
 */
static void Gtzc_Isr( void )
{
    GtzcPriv_Handle_IllegalAccess();
}
#endif /* GTZC_TZIC1 */

/* ========================= EXPORTED FUNCTIONS =============================== */

/**
 * \brief Gets the version of the module.
 *
 * \return Version of the module.
 */
gtzc_ModuleVersion_t Gtzc_Get_ModuleVersion( void )
{
    gtzc_ModuleVersion_t version;

    version.Major = GTZC_VERSION_MAJOR;
    version.Minor = GTZC_VERSION_MINOR;
    version.Patch = GTZC_VERSION_PATCH;

    return ( version );
}


/**
 * \brief Fills the configuration with the safe defaults: no attribute, no SRAM range, no region, no
 *        illegal access source, no lock, no callback, interrupt priority 0.
 *
 * \param gtzcConfig [out] : Pointer to the configuration structure.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a null pointer.
 */
gtzc_RequestState_t Gtzc_Get_DefaultConfig( gtzc_Config_t * const gtzcConfig )
{
    gtzc_RequestState_t retState = GTZC_REQUEST_ERROR;

    if( GTZC_NULL_PTR != gtzcConfig )
    {
        gtzcConfig->PeriphList            = GTZC_NULL_PTR;
        gtzcConfig->PeriphListCnt         = 0u;
        gtzcConfig->SramList              = GTZC_NULL_PTR;
        gtzcConfig->SramListCnt           = 0u;
        gtzcConfig->RegionList            = GTZC_NULL_PTR;
        gtzcConfig->RegionListCnt         = 0u;
        gtzcConfig->IllegalAccessList     = GTZC_NULL_PTR;
        gtzcConfig->IllegalAccessListCnt  = 0u;
        gtzcConfig->ConfigLock            = GTZC_FUNCTION_INACTIVE;
        gtzcConfig->IllegalAccessCallback = GTZC_NULL_PTR;
        gtzcConfig->IrqPriority           = 0u;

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
 * \brief Initializes the module: reads the TrustZone state from the Flash module (\ref Flash_Init must be
 *        done before), enables the clock of the controller, applies the lists of the configuration and the
 *        lock request, enables the illegal access interrupt when a callback is configured.
 *
 * The configuration is checked completely before the first register is written. The module is
 * deinitialized when an item fails (a request which the state of the code does not allow, a locked
 * configuration). The attributes already written stay in force.
 *
 * \param gtzcConfig [in] : Pointer to the configuration structure.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR otherwise (invalid configuration, module already
 *         initialized, TrustZone state not available, an item can not be applied).
 */
gtzc_RequestState_t Gtzc_Init( const gtzc_Config_t * const gtzcConfig )
{
    gtzc_RequestState_t  retState = GTZC_REQUEST_ERROR;
    gtzc_FunctionState_t started  = GTZC_FUNCTION_INACTIVE;

    if( ( GTZC_NULL_PTR           != gtzcConfig                ) &&
        ( GTZC_FUNCTION_INACTIVE  == gtzc_Instance.Initialized )    )
    {
        retState = GtzcPriv_Check_Config( gtzcConfig );

        if( GTZC_REQUEST_OK == retState )
        {
            retState = GtzcPriv_Start();
            started  = gtzc_Instance.Initialized;
        }
        else
        {
            /* Invalid configuration, nothing was started */
        }

        if( GTZC_REQUEST_OK == retState )
        {
            retState = GtzcPriv_Check_Requests( gtzcConfig );
        }
        else
        {
            /* The module is not started, no action required */
        }

        if( GTZC_REQUEST_OK == retState )
        {
            retState = GtzcPriv_Apply_Config( gtzcConfig );
        }
        else
        {
            /* A request is impossible, no register was written */
        }

        if( ( GTZC_REQUEST_OK      == retState                ) &&
            ( GTZC_FUNCTION_ACTIVE == gtzcConfig->ConfigLock )    )
        {
            retState = Gtzc_Set_ConfigLock();
        }
        else
        {
            /* No lock requested or the configuration failed, no action required */
        }

        if( ( GTZC_REQUEST_OK      != retState ) &&
            ( GTZC_FUNCTION_ACTIVE == started  )    )
        {
            (void)Gtzc_Deinit();
        }
        else
        {
            /* Initialization succeeded or nothing was started, no action required */
        }
    }
    else
    {
        /* Invalid parameter or module already initialized, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Deinitializes the module: disables the illegal access reports and the interrupt and forgets
 *        the callback.
 *
 * The attributes stay in force and the controller clock stays enabled (see the file header).
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized.
 */
gtzc_RequestState_t Gtzc_Deinit( void )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( GTZC_REQUEST_OK == retState )
    {
#if defined(GTZC_TZIC1)
        gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

        if( GTZC_FUNCTION_ACTIVE == gtzc_Instance.IrqActive )
        {
            (void)Nvic_Set_PeriphIrq_Inactive( NVIC_PERIPH_IRQ_GTZC );
            gtzc_Instance.IrqActive = GTZC_FUNCTION_INACTIVE;
        }
        else
        {
            /* The interrupt was not enabled by the module, no action required */
        }

        if( GTZC_FUNCTION_ACTIVE == secureAccess )
        {
            for( gtzc_RegIdx_t group = 0u; ( GTZC_REG_GROUP_CNT > group ); group++ )
            {
                Gtzc_Write_RegVal( GTZC_REG_TZIC_IER, GTZC_REG_NO_INST, group, GTZC_REG_NO_BITS );
            }
        }
        else
        {
            /* The TZIC was not accessible, no action required */
        }
#endif /* GTZC_TZIC1 */

        gtzc_Instance.Callback    = GTZC_NULL_PTR;
        gtzc_Instance.TzActive    = GTZC_FUNCTION_INACTIVE;
        gtzc_Instance.Initialized = GTZC_FUNCTION_INACTIVE;
    }
    else
    {
        /* Module not initialized, no action required */
    }

    return ( retState );
}


/**
 * \brief Reports the pending illegal access events (polled alternative of the interrupt).
 *
 * Does nothing when the module is not initialized, when the TZIC is not accessible, when no callback is configured
 * (the flags are left for \ref Gtzc_Get_IllegalAccessStatus), when the interrupt is enabled (it reports the
 * events) or when no event is pending.
 */
void Gtzc_Task( void )
{
    gtzc_RequestState_t initState    = GtzcPriv_Check_Initialized();
    gtzc_RequestState_t tzicState    = GtzcPriv_Check_Tzic();

    if( ( GTZC_REQUEST_OK        == initState                ) &&
        ( GTZC_REQUEST_OK        == tzicState                ) &&
        ( GTZC_NULL_PTR          != gtzc_Instance.Callback   ) &&
        ( GTZC_FUNCTION_INACTIVE == gtzc_Instance.IrqActive  )    )
    {
        GtzcPriv_Handle_IllegalAccess();
    }
    else
    {
        /* Not initialized, no access to the TZIC, no callback or the interrupt reports the events */
    }
}


/**
 * \brief Sets the security and privilege attribute of a peripheral and verifies it by reading it back.
 *
 * A request to change the security attribute needs the secure access (secure state build and TrustZone
 * enabled). Without it only the privilege attribute of a peripheral which is already in the required
 * security state can be changed. The request is checked before a register is written.
 *
 * \param periph    [in] : Peripheral.
 * \param security  [in] : Required security attribute.
 * \param privilege [in] : Required privilege attribute.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         parameter, a request the state of the code does not allow or a locked configuration.
 */
gtzc_RequestState_t Gtzc_Set_PeriphAttribute( gtzc_Periph_t periph,
                                              gtzc_Security_t security,
                                              gtzc_Privilege_t privilege )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Check_PeriphRequest( periph, security, privilege );
    }
    else
    {
        /* Module not initialized, no action required */
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Write_PeriphAttr( periph, security, privilege );
    }
    else
    {
        /* The request is impossible, no register was written */
    }

    return ( retState );
}


/**
 * \brief Gets the security and privilege attribute of a peripheral (no side effects).
 *
 * \param periph    [in]  : Peripheral.
 * \param attribute [out] : Attributes of the peripheral.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         peripheral or a null pointer.
 */
gtzc_RequestState_t Gtzc_Get_PeriphAttribute( gtzc_Periph_t periph, gtzc_Attribute_t * const attribute )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();
    gtzc_RegIdx_t       regIdx   = 0u;
    uint32_t            bitMask  = GTZC_REG_NO_BITS;

    if( ( GTZC_REQUEST_OK == retState ) &&
        ( GTZC_NULL_PTR   != attribute )    )
    {
        retState = Gtzc_Get_PeriphBit( periph, &regIdx, &bitMask );
    }
    else
    {
        /* Module not initialized or null pointer, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    if( GTZC_REQUEST_OK == retState )
    {
        GtzcPriv_Read_PeriphAttr( regIdx, bitMask, attribute );
    }
    else
    {
        /* Invalid request, no action required */
    }

    return ( retState );
}


/**
 * \brief Sets the attributes of a table of peripherals.
 *
 * Every item is checked before the first register is written, then the items are applied in the order of
 * the table; the application stops at the first item which can not be set.
 *
 * \param list    [in] : Table of the peripherals with their attributes.
 * \param listCnt [in] : Number of the items of the table (at least one).
 *
 * \return GTZC_REQUEST_OK when every item is set, GTZC_REQUEST_ERROR otherwise.
 */
gtzc_RequestState_t Gtzc_Set_PeriphAttributeList( const gtzc_PeriphAttribute_t * const list,
                                                  gtzc_ListCnt_t listCnt )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( ( GTZC_REQUEST_OK == retState ) &&
        ( GTZC_NULL_PTR   != list     ) &&
        ( 0u              <  listCnt  )    )
    {
        for( gtzc_ListCnt_t idx = 0u;
             ( listCnt > idx ) &&
             ( GTZC_REQUEST_OK == retState );
             idx++ )
        {
            retState = GtzcPriv_Check_PeriphRequest( list[ idx ].Periph, list[ idx ].Security, list[ idx ].Privilege );
        }

        for( gtzc_ListCnt_t idx = 0u;
             ( listCnt > idx ) &&
             ( GTZC_REQUEST_OK == retState );
             idx++ )
        {
            retState = GtzcPriv_Write_PeriphAttr( list[ idx ].Periph, list[ idx ].Security, list[ idx ].Privilege );
        }
    }
    else
    {
        /* Module not initialized or invalid parameter, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets the attributes of a bus master. The bus masters of the STM32H5 get their attributes from the
 *        peripheral attribute or from their own registers, so the function has no meaning on this family.
 *
 * \param master    [in] : Bus master (the list is empty).
 * \param security  [in] : Required security attribute.
 * \param privilege [in] : Required privilege attribute.
 *
 * \return GTZC_REQUEST_ERROR always.
 */
gtzc_RequestState_t Gtzc_Set_MasterAttribute( gtzc_Master_t master,
                                              gtzc_Security_t security,
                                              gtzc_Privilege_t privilege )
{
    (void)master;
    (void)security;
    (void)privilege;

    return ( GTZC_REQUEST_ERROR );
}


/**
 * \brief Sets the security and privilege attribute of one block of an SRAM and verifies it by reading it back.
 *
 * A change of the security attribute needs the secure access; a block of a locked super-block can not be
 * changed. The content of the block is kept (it is not erased).
 *
 * \param sram      [in] : SRAM.
 * \param blockIdx  [in] : Index of the block (counted from the start of the SRAM, block size
 *                         \ref GTZC_SRAM_BLOCK_SIZE_BYTE).
 * \param security  [in] : Required security attribute.
 * \param privilege [in] : Required privilege attribute.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         parameter, a request the state of the code does not allow or a locked super-block.
 */
gtzc_RequestState_t Gtzc_Set_SramBlockAttribute( gtzc_Sram_t sram,
                                                 gtzc_BlockIdx_t blockIdx,
                                                 gtzc_Security_t security,
                                                 gtzc_Privilege_t privilege )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Check_SramItem( sram, security, privilege );
    }
    else
    {
        /* Module not initialized, no action required */
    }

    if( ( GTZC_REQUEST_OK == retState ) &&
        ( ( gtzc_SramWindow[ sram ].Size / gtzc_SramWindow[ sram ].Granule ) > blockIdx ) )
    {
        retState = GtzcPriv_Apply_SramBlocks( sram, blockIdx, 1u, security, privilege, GTZC_FUNCTION_INACTIVE );

        if( GTZC_REQUEST_OK == retState )
        {
            retState = GtzcPriv_Apply_SramBlocks( sram, blockIdx, 1u, security, privilege, GTZC_FUNCTION_ACTIVE );
        }
        else
        {
            /* The request is impossible, no register was written */
        }
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets the security and privilege attribute of a range of an SRAM.
 *
 * The range is rounded inwards to whole blocks (never wider than requested); the call fails when the range
 * is empty after the rounding or not inside the SRAM (either alias of the address is accepted). The request
 * is checked before the first register is written. The content of the blocks is kept (it is not erased).
 *
 * \param sram         [in] : SRAM.
 * \param startAddress [in] : First address of the range.
 * \param size         [in] : Size of the range in bytes.
 * \param security     [in] : Required security attribute.
 * \param privilege    [in] : Required privilege attribute.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         parameter, a request the state of the code does not allow or a locked super-block.
 */
gtzc_RequestState_t Gtzc_Set_SramRangeAttribute( gtzc_Sram_t sram,
                                                 gtzc_Address_t startAddress,
                                                 gtzc_Size_t size,
                                                 gtzc_Security_t security,
                                                 gtzc_Privilege_t privilege )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();
    gtzc_SramRange_t    sramRange;

    sramRange.Sram         = sram;
    sramRange.StartAddress = startAddress;
    sramRange.Size         = size;
    sramRange.Security     = security;
    sramRange.Privilege    = privilege;

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Apply_SramRange( &sramRange, GTZC_FUNCTION_INACTIVE );
    }
    else
    {
        /* Module not initialized, no action required */
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Apply_SramRange( &sramRange, GTZC_FUNCTION_ACTIVE );
    }
    else
    {
        /* The request is impossible, no register was written */
    }

    return ( retState );
}


/**
 * \brief Gets the security and privilege attribute of one block of an SRAM (no side effects).
 *
 * \param sram      [in]  : SRAM.
 * \param blockIdx  [in]  : Index of the block.
 * \param attribute [out] : Attributes of the block (a line without the security configuration reports the
 *                          nonsecure attribute).
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         parameter or a null pointer.
 */
gtzc_RequestState_t Gtzc_Get_SramBlockAttribute( gtzc_Sram_t sram,
                                                 gtzc_BlockIdx_t blockIdx,
                                                 gtzc_Attribute_t * const attribute )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( ( GTZC_REQUEST_OK == retState ) &&
        ( GTZC_SRAM_CNT   >  sram     ) &&
        ( GTZC_NULL_PTR   != attribute )    )
    {
        gtzc_Cnt_t blockCnt = ( gtzc_SramWindow[ sram ].Size / gtzc_SramWindow[ sram ].Granule );

        if( blockCnt > blockIdx )
        {
            gtzc_Cnt_t super   = ( blockIdx / GTZC_SUPERBLOCK_BLOCK_CNT );
            uint32_t   bitMask = ( 1u << ( blockIdx % GTZC_SUPERBLOCK_BLOCK_CNT ) );
            uint32_t   privBit = Gtzc_Get_RegBit( GTZC_REG_MPCBB_PRIVCFGR, sram, super, bitMask );

            attribute->Security = GTZC_NON_SECURE;
#if defined(GTZC_TZIC1)
            uint32_t secBit = Gtzc_Get_RegBit( GTZC_REG_MPCBB_SECCFGR, sram, super, bitMask );

            if( GTZC_REG_NO_BITS != secBit )
            {
                attribute->Security = GTZC_SECURE;
            }
            else
            {
                /* Nonsecure block, no action required */
            }
#endif /* GTZC_TZIC1 */

            if( GTZC_REG_NO_BITS != privBit )
            {
                attribute->Privilege = GTZC_PRIVILEGED;
            }
            else
            {
                attribute->Privilege = GTZC_UNPRIVILEGED;
            }
        }
        else
        {
            /* Block index outside of the SRAM, no action required */
            retState = GTZC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Module not initialized or invalid parameter, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets (or disables) a watermark region and verifies it by reading it back.
 *
 * The range (inside the memory window, rounded inwards to the granularity of the region) must not be empty
 * and must not overlap the other subregion of the same memory; otherwise the call is rejected before a
 * register is written. On the line with the TrustZone the call needs the secure access.
 *
 * \param region       [in] : Watermark region.
 * \param regionConfig [in] : Region configuration.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         parameter, a request the state of the code does not allow or a locked subregion.
 */
gtzc_RequestState_t Gtzc_Set_WatermarkRegion( gtzc_Region_t region,
                                              const gtzc_RegionConfig_t * const regionConfig )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Apply_Region( region, regionConfig, GTZC_FUNCTION_INACTIVE );
    }
    else
    {
        /* Module not initialized, no action required */
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Apply_Region( region, regionConfig, GTZC_FUNCTION_ACTIVE );
    }
    else
    {
        /* The request is impossible, no register was written */
    }

    return ( retState );
}


/**
 * \brief Gets the configuration of a watermark region (no side effects).
 *
 * The start address is returned in the alias of the build (secure alias for the secure state build). On the
 * line with the TrustZone the call needs the secure access.
 *
 * \param region       [in]  : Watermark region.
 * \param regionConfig [out] : Region configuration.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         region, a null pointer or a state of the code which can not read the registers.
 */
gtzc_RequestState_t Gtzc_Get_WatermarkRegion( gtzc_Region_t region, gtzc_RegionConfig_t * const regionConfig )
{
    gtzc_RequestState_t  retState     = GtzcPriv_Check_Initialized();
    gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

    if( ( GTZC_REQUEST_OK == retState        ) &&
        ( GTZC_REGION_CNT >  region          ) &&
        ( GTZC_NULL_PTR   != regionConfig    )    )
    {
#if defined(GTZC_TZIC1)
        if( GTZC_FUNCTION_INACTIVE == secureAccess )
        {
            /* The registers of the watermark controller are secure access only */
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The secure access is available, no action required */
        }
#else
        (void)secureAccess;
#endif /* GTZC_TZIC1 */
    }
    else
    {
        /* Module not initialized or invalid parameter, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    if( GTZC_REQUEST_OK == retState )
    {
        uint32_t cfgValue = Gtzc_Get_RegVal( GTZC_REG_TZSC_MPCWM_CFGR, region, GTZC_REG_NO_IDX, GTZC_REG_ALL_BITS );
        uint32_t rValue   = Gtzc_Get_RegVal( GTZC_REG_TZSC_MPCWM_R, region, GTZC_REG_NO_IDX, GTZC_REG_ALL_BITS );
        gtzc_Cnt_t first  = ( ( rValue & GTZC_TZSC_MPCWMR_SUBZ_START_Msk ) >> GTZC_TZSC_MPCWMR_SUBZ_START_Pos );
        gtzc_Cnt_t length = ( ( rValue & GTZC_TZSC_MPCWMR_SUBZ_LENGTH_Msk ) >> GTZC_TZSC_MPCWMR_SUBZ_LENGTH_Pos );

        const gtzc_MemWindow_t * window = &gtzc_RegionWindow[ region ];

        if( GTZC_FUNCTION_ACTIVE == GTZC_SECURE_STATE_BUILD )
        {
            regionConfig->StartAddress = ( window->BaseS + ( first * window->Granule ) );
        }
        else
        {
            regionConfig->StartAddress = ( window->BaseNs + ( first * window->Granule ) );
        }

        regionConfig->Size      = ( length * window->Granule );
        regionConfig->State     = GTZC_FUNCTION_INACTIVE;
        regionConfig->Security  = GTZC_NON_SECURE;
        regionConfig->Privilege = GTZC_UNPRIVILEGED;

        if( GTZC_REG_NO_BITS != ( cfgValue & GTZC_TZSC_MPCWM_CFGR_SREN_Msk ) )
        {
            regionConfig->State = GTZC_FUNCTION_ACTIVE;
        }
        else
        {
            /* The subregion is disabled, no action required */
        }
#if defined(GTZC_TZIC1)
        if( GTZC_REG_NO_BITS != ( cfgValue & GTZC_TZSC_MPCWM_CFGR_SEC_Msk ) )
        {
            regionConfig->Security = GTZC_SECURE;
        }
        else
        {
            /* Nonsecure subregion, no action required */
        }
#endif /* GTZC_TZIC1 */

        if( GTZC_REG_NO_BITS != ( cfgValue & GTZC_TZSC_MPCWM_CFGR_PRIV_Msk ) )
        {
            regionConfig->Privilege = GTZC_PRIVILEGED;
        }
        else
        {
            /* Unprivileged subregion, no action required */
        }
    }
    else
    {
        /* Invalid request, no action required */
    }

    return ( retState );
}


/**
 * \brief Enables the illegal access report (flag and interrupt) of a source.
 *
 * Needs the secure access (the TZIC is accessible with secure transactions only).
 *
 * \param source [in] : Illegal access source.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         source or a state of the code which can not access the TZIC.
 */
gtzc_RequestState_t Gtzc_Set_IllegalAccessActive( gtzc_IllegalSource_t source )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Set_IllegalEnable( source, GTZC_FUNCTION_ACTIVE );
    }
    else
    {
        /* Module not initialized, no action required */
    }

    return ( retState );
}


/**
 * \brief Disables the illegal access report of a source.
 *
 * \param source [in] : Illegal access source.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         source or a state of the code which can not access the TZIC.
 */
gtzc_RequestState_t Gtzc_Set_IllegalAccessInactive( gtzc_IllegalSource_t source )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Set_IllegalEnable( source, GTZC_FUNCTION_INACTIVE );
    }
    else
    {
        /* Module not initialized, no action required */
    }

    return ( retState );
}


/**
 * \brief Gets the illegal access flag of a source (no side effects).
 *
 * \param source    [in]  : Illegal access source.
 * \param flagState [out] : Active when an illegal access of the source is pending.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         source, a null pointer or a state of the code which can not access the TZIC.
 */
gtzc_RequestState_t Gtzc_Get_IllegalAccessStatus( gtzc_IllegalSource_t source, gtzc_FlagState_t * const flagState )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();
    gtzc_RegIdx_t       regIdx   = 0u;
    uint32_t            bitMask  = GTZC_REG_NO_BITS;

    if( ( GTZC_REQUEST_OK == retState ) &&
        ( GTZC_NULL_PTR   != flagState )    )
    {
        retState = GtzcPriv_Check_Tzic();
    }
    else
    {
        /* Module not initialized or null pointer, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = Gtzc_Get_SourceBit( source, &regIdx, &bitMask );
    }
    else
    {
        /* No access to the TZIC, no action required */
    }

#if defined(GTZC_TZIC1)
    if( GTZC_REQUEST_OK == retState )
    {
        uint32_t flagBit = Gtzc_Get_RegBit( GTZC_REG_TZIC_SR, GTZC_REG_NO_INST, regIdx, bitMask );

        if( GTZC_REG_NO_BITS != flagBit )
        {
            *flagState = GTZC_FLAG_ACTIVE;
        }
        else
        {
            *flagState = GTZC_FLAG_INACTIVE;
        }
    }
    else
    {
        /* Invalid source or no access, no action required */
    }
#endif /* GTZC_TZIC1 */

    return ( retState );
}


/**
 * \brief Clears the illegal access flag of a source.
 *
 * \param source [in] : Illegal access source.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, an invalid
 *         source or a state of the code which can not access the TZIC.
 */
gtzc_RequestState_t Gtzc_Set_IllegalAccessClear( gtzc_IllegalSource_t source )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();
    gtzc_RegIdx_t       regIdx   = 0u;
    uint32_t            bitMask  = GTZC_REG_NO_BITS;

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Check_Tzic();
    }
    else
    {
        /* Module not initialized, no action required */
    }

    if( GTZC_REQUEST_OK == retState )
    {
        retState = Gtzc_Get_SourceBit( source, &regIdx, &bitMask );
    }
    else
    {
        /* No access to the TZIC, no action required */
    }

#if defined(GTZC_TZIC1)
    if( GTZC_REQUEST_OK == retState )
    {
        Gtzc_Write_RegVal( GTZC_REG_TZIC_FCR, GTZC_REG_NO_INST, regIdx, bitMask );
    }
    else
    {
        /* Invalid source or no access, no action required */
    }
#endif /* GTZC_TZIC1 */

    return ( retState );
}


/**
 * \brief Locks the peripheral attributes (TZSC) until the next reset.
 *        Also locks every watermark subregion and, for every SRAM, the control register and every super-block
 *        (MPCBB).
 *
 * Needs the secure access on the line with the TrustZone. The lock bits are verified by reading them
 * back. After the lock every change of the locked configuration is reported as an error.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, a state of
 *         the code which can not write the lock bits, a line without a lock or a lock bit which did not take.
 */
gtzc_RequestState_t Gtzc_Set_ConfigLock( void )
{
    gtzc_RequestState_t  retState     = GtzcPriv_Check_Initialized();
    gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

#if defined(GTZC_TZIC1)
    if( ( GTZC_REQUEST_OK        == retState     ) &&
        ( GTZC_FUNCTION_INACTIVE == secureAccess )    )
    {
        /* The lock bits are secure access only */
        retState = GTZC_REQUEST_ERROR;
    }
    else
    {
        /* The secure access is available or the module is not initialized, no action required */
    }

    if( GTZC_REQUEST_OK == retState )
    {
        Gtzc_Set_RegBit( GTZC_REG_TZSC_CR, GTZC_REG_NO_INST, GTZC_REG_NO_IDX, GTZC_TZSC_CR_LCK_Msk );

        for( gtzc_RegInst_t sram = 0u; ( GTZC_SRAM_CNT > sram ); sram++ )
        {
            Gtzc_Set_RegBit( GTZC_REG_MPCBB_CFGLOCK, sram, GTZC_REG_NO_IDX, GtzcPriv_Get_SuperMask( sram ) );
            Gtzc_Set_RegBit( GTZC_REG_MPCBB_CR, sram, GTZC_REG_NO_IDX, GTZC_MPCBB_CR_GLOCK );
        }
    }
    else
    {
        /* Module not initialized or no secure access, no action required */
    }
#else
    (void)secureAccess;
#endif /* GTZC_TZIC1 */

    if( GTZC_REQUEST_OK == retState )
    {
        for( gtzc_RegInst_t region = 0u; ( GTZC_REGION_CNT > region ); region++ )
        {
            Gtzc_Set_RegBit( GTZC_REG_TZSC_MPCWM_CFGR, region, GTZC_REG_NO_IDX, GTZC_TZSC_MPCWM_CFGR_SRLOCK_Msk );
        }
    }
    else
    {
        /* Nothing to lock, no action required */
    }

    if( GTZC_REQUEST_OK == retState )
    {
        gtzc_LockState_t lockState;

        retState = Gtzc_Get_LockState( &lockState );

#if defined(GTZC_TZIC1)
        if( ( GTZC_REQUEST_OK        == retState          ) &&
            ( GTZC_FUNCTION_INACTIVE == lockState.Periph  )    )
        {
            /* The lock bit did not take */
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The peripheral attributes are locked, no action required */
        }

        for( gtzc_RegInst_t sram = 0u; ( GTZC_SRAM_CNT > sram ); sram++ )
        {
            if( ( GTZC_REQUEST_OK        == retState             ) &&
                ( GTZC_FUNCTION_INACTIVE == lockState.Sram[sram] )    )
            {
                /* The lock bits did not take */
                retState = GTZC_REQUEST_ERROR;
            }
            else
            {
                /* The SRAM is locked, no action required */
            }
        }
#endif /* GTZC_TZIC1 */

        for( gtzc_RegInst_t region = 0u; ( GTZC_REGION_CNT > region ); region++ )
        {
            if( ( GTZC_REQUEST_OK        == retState                 ) &&
                ( GTZC_FUNCTION_INACTIVE == lockState.Region[region] )    )
            {
                /* The lock bit did not take */
                retState = GTZC_REQUEST_ERROR;
            }
            else
            {
                /* The subregion is locked, no action required */
            }
        }
    }
    else
    {
        /* No lock written, no action required */
    }

    return ( retState );
}


/**
 * \brief Gets the state of the configuration locks (no side effects).
 *
 * Needs the secure access on the line with the TrustZone (the lock registers are secure access only).
 *
 * \param lockState [out] : State of the locks, see \ref gtzc_LockState_t.
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, a null
 *         pointer or a state of the code which can not read the lock registers.
 */
gtzc_RequestState_t Gtzc_Get_LockState( gtzc_LockState_t * const lockState )
{
    gtzc_RequestState_t  retState     = GtzcPriv_Check_Initialized();
    gtzc_FunctionState_t secureAccess = GtzcPriv_Get_SecureAccess();

    if( ( GTZC_REQUEST_OK == retState  ) &&
        ( GTZC_NULL_PTR   != lockState )    )
    {
        /* Valid request, no action required */
    }
    else
    {
        retState = GTZC_REQUEST_ERROR;
    }

#if defined(GTZC_TZIC1)
    if( ( GTZC_REQUEST_OK        == retState     ) &&
        ( GTZC_FUNCTION_INACTIVE == secureAccess )    )
    {
        /* The lock registers are secure access only */
        retState = GTZC_REQUEST_ERROR;
    }
    else
    {
        /* The secure access is available or the request is invalid, no action required */
    }
#else
    (void)secureAccess;
#endif /* GTZC_TZIC1 */

    if( GTZC_REQUEST_OK == retState )
    {
        lockState->Periph = GTZC_FUNCTION_INACTIVE;

        for( gtzc_RegInst_t sram = 0u; ( GTZC_SRAM_CNT > sram ); sram++ )
        {
            lockState->Sram[ sram ] = GTZC_FUNCTION_INACTIVE;
        }

        for( gtzc_RegInst_t region = 0u; ( GTZC_REGION_CNT > region ); region++ )
        {
            lockState->Region[ region ] = GTZC_FUNCTION_INACTIVE;
        }

#if defined(GTZC_TZIC1)
        uint32_t periphLock = Gtzc_Get_RegBit( GTZC_REG_TZSC_CR,
                                               GTZC_REG_NO_INST,
                                               GTZC_REG_NO_IDX,
                                               GTZC_TZSC_CR_LCK_Msk );

        if( GTZC_REG_NO_BITS != periphLock )
        {
            lockState->Periph = GTZC_FUNCTION_ACTIVE;
        }
        else
        {
            /* The peripheral attributes are not locked, no action required */
        }

        for( gtzc_RegInst_t sram = 0u; ( GTZC_SRAM_CNT > sram ); sram++ )
        {
            uint32_t superMask = GtzcPriv_Get_SuperMask( sram );
            uint32_t superLock = Gtzc_Get_RegBit( GTZC_REG_MPCBB_CFGLOCK, sram, GTZC_REG_NO_IDX, superMask );
            uint32_t globalLock = Gtzc_Get_RegBit( GTZC_REG_MPCBB_CR, sram, GTZC_REG_NO_IDX, GTZC_MPCBB_CR_GLOCK );

            if( ( superMask            == superLock           ) &&
                ( GTZC_MPCBB_CR_GLOCK  == globalLock          )    )
            {
                lockState->Sram[ sram ] = GTZC_FUNCTION_ACTIVE;
            }
            else
            {
                /* The SRAM is not completely locked, no action required */
            }
        }
#endif /* GTZC_TZIC1 */

        for( gtzc_RegInst_t region = 0u; ( GTZC_REGION_CNT > region ); region++ )
        {
            uint32_t regionLock = Gtzc_Get_RegBit( GTZC_REG_TZSC_MPCWM_CFGR,
                                                   region,
                                                   GTZC_REG_NO_IDX,
                                                   GTZC_TZSC_MPCWM_CFGR_SRLOCK_Msk );

            if( GTZC_REG_NO_BITS != regionLock )
            {
                lockState->Region[ region ] = GTZC_FUNCTION_ACTIVE;
            }
            else
            {
                /* The subregion is not locked, no action required */
            }
        }
    }
    else
    {
        /* Invalid request, no action required */
    }

    return ( retState );
}


/**
 * \brief Sets the priority of the illegal access interrupt.
 *
 * Needs the secure access (the interrupt belongs to the secure state).
 *
 * \param irqPriority [in] : Interrupt priority (0 - highest priority).
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, a state of
 *         the code which can not configure the interrupt or an invalid priority.
 */
gtzc_RequestState_t Gtzc_Set_IrqPriority( gtzc_IrqPrio_t irqPriority )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( GTZC_REQUEST_OK == retState )
    {
        retState = GtzcPriv_Check_Tzic();
    }
    else
    {
        /* Module not initialized, no action required */
    }

#if defined(GTZC_TZIC1)
    if( GTZC_REQUEST_OK == retState )
    {
        nvic_RequestState_t nvicState = Nvic_Set_PeriphIrq_Prio( NVIC_PERIPH_IRQ_GTZC, irqPriority );

        if( NVIC_REQUEST_OK != nvicState )
        {
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The priority is set, no action required */
        }
    }
    else
    {
        /* No access to the interrupt, no action required */
    }
#else
    (void)irqPriority;
#endif /* GTZC_TZIC1 */

    return ( retState );
}


/**
 * \brief Gets the priority of the illegal access interrupt (no side effects).
 *
 * \param irqPriority [out] : Interrupt priority (0 - highest priority).
 *
 * \return GTZC_REQUEST_OK on success, GTZC_REQUEST_ERROR for a module which is not initialized, a null
 *         pointer or a state of the code which can not read the interrupt priority.
 */
gtzc_RequestState_t Gtzc_Get_IrqPriority( gtzc_IrqPrio_t * const irqPriority )
{
    gtzc_RequestState_t retState = GtzcPriv_Check_Initialized();

    if( ( GTZC_REQUEST_OK == retState    ) &&
        ( GTZC_NULL_PTR   != irqPriority )    )
    {
        retState = GtzcPriv_Check_Tzic();
    }
    else
    {
        /* Module not initialized or null pointer, no action required */
        retState = GTZC_REQUEST_ERROR;
    }

#if defined(GTZC_TZIC1)
    if( GTZC_REQUEST_OK == retState )
    {
        nvic_RequestState_t nvicState = Nvic_Get_PeriphIrq_Prio( NVIC_PERIPH_IRQ_GTZC, irqPriority );

        if( NVIC_REQUEST_OK != nvicState )
        {
            retState = GTZC_REQUEST_ERROR;
        }
        else
        {
            /* The priority is read, no action required */
        }
    }
    else
    {
        /* No access to the interrupt, no action required */
    }
#else
    (void)irqPriority;
#endif /* GTZC_TZIC1 */

    return ( retState );
}
