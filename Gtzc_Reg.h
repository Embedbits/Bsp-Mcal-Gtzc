/**
 * \author Mr.Nobody
 * \file Gtzc_Reg.h
 * \ingroup Gtzc
 * \brief Gtzc module Reg component header file
 *
 * This component contains the functionality for register operations. It is
 * private to the module (the register access is not shared with other
 * modules). The registers belong to four blocks (TZSC, TZIC, MPCBB, MPCWM
 * subregions of the TZSC): every accessor takes the register identification,
 * the instance (SRAM of an MPCBB register, region of an MPCWM register) and
 * the index of the register inside its array (group of a TZSC / TZIC
 * register, super-block of an MPCBB register).
 *
 */

#ifndef GTZC_REG_GTZC_REG_H
#define GTZC_REG_GTZC_REG_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include "Gtzc_Types.h"                     /* Module types definition        */
/* ============================= TYPEDEFS =================================== */

/** \brief List of the register arrays used by the module */
typedef enum
{
    GTZC_REG_TZSC_PRIVCFGR   = 0u, /**< TZSC privilege configuration registers 1 to 3 (index: group)            */
    GTZC_REG_TZSC_MPCWM_CFGR     , /**< Watermark subregion configuration register (instance: region)           */
    GTZC_REG_TZSC_MPCWM_R        , /**< Watermark subregion start and length register (instance: region)        */
    GTZC_REG_MPCBB_PRIVCFGR      , /**< MPCBB privilege configuration registers (instance: SRAM, index: super-block) */
#if defined(GTZC_TZIC1)
    GTZC_REG_TZSC_CR             , /**< TZSC control register (configuration lock)                              */
    GTZC_REG_TZSC_SECCFGR        , /**< TZSC secure configuration registers 1 to 3 (index: group)               */
    GTZC_REG_TZIC_IER            , /**< TZIC interrupt enable registers 1 to 4 (index: group)                   */
    GTZC_REG_TZIC_SR             , /**< TZIC status registers 1 to 4 (index: group)                             */
    GTZC_REG_TZIC_FCR            , /**< TZIC flag clear registers 1 to 4 (index: group)                         */
    GTZC_REG_MPCBB_CR            , /**< MPCBB control register (instance: SRAM)                                 */
    GTZC_REG_MPCBB_CFGLOCK       , /**< MPCBB configuration lock register (instance: SRAM)                      */
    GTZC_REG_MPCBB_SECCFGR       , /**< MPCBB security configuration registers (instance: SRAM, index: super-block) */
#endif
    GTZC_REG_CNT                   /**< Count of available register arrays                                      */
}   gtzc_RegId_t;


/** \brief Index of the register groups of the TZSC and TZIC registers (the groups of the peripheral bits) */
typedef enum
{
    GTZC_REG_GROUP_1 = 0u, /**< Registers 1: peripherals of the first group  */
    GTZC_REG_GROUP_2     , /**< Registers 2: peripherals of the second group */
    GTZC_REG_GROUP_3     , /**< Registers 3: peripherals of the third group  */
    GTZC_REG_GROUP_4     , /**< Registers 4: always secure resources (TZIC only) */
    GTZC_REG_GROUP_CNT     /**< Count of the register groups                 */
}   gtzc_RegGroup_t;


/** \brief Type used to store the instance of a register array (SRAM or region) */
typedef uint32_t gtzc_RegInst_t;


/** \brief Type used to store the index of a register inside its array */
typedef uint32_t gtzc_RegIdx_t;

/* ========================= SYMBOLIC CONSTANTS ============================= */

/* ========================= EXPORTED MACROS ================================ */

/* ========================= EXPORTED VARIABLES ============================= */

/* ======================== EXPORTED FUNCTIONS ============================== */

/* ---------------------------- Generic accessors --------------------------- */

void                  Gtzc_Set_RegBit            ( gtzc_RegId_t regId,
                                                   gtzc_RegInst_t regInst,
                                                   gtzc_RegIdx_t regIdx,
                                                   uint32_t bitMask );
void                  Gtzc_Reset_RegBit          ( gtzc_RegId_t regId,
                                                   gtzc_RegInst_t regInst,
                                                   gtzc_RegIdx_t regIdx,
                                                   uint32_t bitMask );
uint32_t              Gtzc_Get_RegBit            ( gtzc_RegId_t regId,
                                                   gtzc_RegInst_t regInst,
                                                   gtzc_RegIdx_t regIdx,
                                                   uint32_t bitMask );

void                  Gtzc_Set_RegVal            ( gtzc_RegId_t regId,
                                                   gtzc_RegInst_t regInst,
                                                   gtzc_RegIdx_t regIdx,
                                                   uint32_t regMask,
                                                   uint32_t regValue );
uint32_t              Gtzc_Get_RegVal            ( gtzc_RegId_t regId,
                                                   gtzc_RegInst_t regInst,
                                                   gtzc_RegIdx_t regIdx,
                                                   uint32_t regMask );

void                  Gtzc_Write_RegVal          ( gtzc_RegId_t regId,
                                                   gtzc_RegInst_t regInst,
                                                   gtzc_RegIdx_t regIdx,
                                                   uint32_t regValue );

/* ---------------------------- Peripheral bit map -------------------------- */

gtzc_RequestState_t   Gtzc_Get_PeriphBit         ( gtzc_Periph_t periph,
                                                   gtzc_RegIdx_t * const regIdx,
                                                   uint32_t * const bitMask );
gtzc_RequestState_t   Gtzc_Get_SourceBit         ( gtzc_IllegalSource_t source,
                                                   gtzc_RegIdx_t * const regIdx,
                                                   uint32_t * const bitMask );

#ifdef __cplusplus
}
#endif

#endif /* GTZC_REG_GTZC_REG_H */
