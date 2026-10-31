/**
 * \author Mr.Nobody
 * \file Gtzc_Port.h
 * \ingroup Gtzc
 * \brief Gtzc module public functionality
 *
 * This file contains all available public functionality, any other files shall
 * not used outside of the module.
 *
 */

#ifndef GTZC_GTZC_PORT_H
#define GTZC_GTZC_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================== INCLUDES ================================== */
#include "Gtzc_Types.h"                     /* Module types definition        */
/* ============================== TYPEDEFS ================================== */

/* ========================== SYMBOLIC CONSTANTS ============================ */

/* ========================== EXPORTED MACROS =============================== */

/* ========================== EXPORTED VARIABLES ============================ */

/* ========================= EXPORTED FUNCTIONS ============================= */

gtzc_ModuleVersion_t        Gtzc_Get_ModuleVersion          ( void );

gtzc_RequestState_t         Gtzc_Init                       ( const gtzc_Config_t * const gtzcConfig );
gtzc_RequestState_t         Gtzc_Deinit                     ( void );
void                        Gtzc_Task                       ( void );

gtzc_RequestState_t         Gtzc_Get_DefaultConfig          ( gtzc_Config_t * const gtzcConfig );

/* -------------------------- Peripherals and masters -------------------------- */

gtzc_RequestState_t         Gtzc_Set_PeriphAttribute        ( gtzc_Periph_t periph,
                                                              gtzc_Security_t security,
                                                              gtzc_Privilege_t privilege );
gtzc_RequestState_t         Gtzc_Get_PeriphAttribute        ( gtzc_Periph_t periph,
                                                              gtzc_Attribute_t * const attribute );
gtzc_RequestState_t         Gtzc_Set_PeriphAttributeList    ( const gtzc_PeriphAttribute_t * const list,
                                                              gtzc_ListCnt_t listCnt );
gtzc_RequestState_t         Gtzc_Set_MasterAttribute        ( gtzc_Master_t master,
                                                              gtzc_Security_t security,
                                                              gtzc_Privilege_t privilege );

/* -------------------------------- SRAM blocks -------------------------------- */

gtzc_RequestState_t         Gtzc_Set_SramBlockAttribute     ( gtzc_Sram_t sram,
                                                              gtzc_BlockIdx_t blockIdx,
                                                              gtzc_Security_t security,
                                                              gtzc_Privilege_t privilege );
gtzc_RequestState_t         Gtzc_Set_SramRangeAttribute     ( gtzc_Sram_t sram,
                                                              gtzc_Address_t startAddress,
                                                              gtzc_Size_t size,
                                                              gtzc_Security_t security,
                                                              gtzc_Privilege_t privilege );
gtzc_RequestState_t         Gtzc_Get_SramBlockAttribute     ( gtzc_Sram_t sram,
                                                              gtzc_BlockIdx_t blockIdx,
                                                              gtzc_Attribute_t * const attribute );

/* ----------------------------- Watermark regions ----------------------------- */

gtzc_RequestState_t         Gtzc_Set_WatermarkRegion        ( gtzc_Region_t region,
                                                              const gtzc_RegionConfig_t * const regionConfig );
gtzc_RequestState_t         Gtzc_Get_WatermarkRegion        ( gtzc_Region_t region,
                                                              gtzc_RegionConfig_t * const regionConfig );

/* ------------------------------ Illegal access ------------------------------- */

gtzc_RequestState_t         Gtzc_Set_IllegalAccessActive    ( gtzc_IllegalSource_t source );
gtzc_RequestState_t         Gtzc_Set_IllegalAccessInactive  ( gtzc_IllegalSource_t source );
gtzc_RequestState_t         Gtzc_Get_IllegalAccessStatus    ( gtzc_IllegalSource_t source,
                                                              gtzc_FlagState_t * const flagState );
gtzc_RequestState_t         Gtzc_Set_IllegalAccessClear     ( gtzc_IllegalSource_t source );

/* ----------------------------------- Lock ------------------------------------ */

gtzc_RequestState_t         Gtzc_Set_ConfigLock             ( void );
gtzc_RequestState_t         Gtzc_Get_LockState              ( gtzc_LockState_t * const lockState );

/* --------------------------------- Interrupt --------------------------------- */

gtzc_RequestState_t         Gtzc_Set_IrqPriority            ( gtzc_IrqPrio_t irqPriority );
gtzc_RequestState_t         Gtzc_Get_IrqPriority            ( gtzc_IrqPrio_t * const irqPriority );

#ifdef __cplusplus
}
#endif

#endif /* GTZC_GTZC_PORT_H */
