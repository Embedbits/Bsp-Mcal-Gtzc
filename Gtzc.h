/**
 * \author Mr.Nobody
 * \file Gtzc.h
 * \ingroup Gtzc
 * \brief Gtzc module common functionality header file.
 *
 * This file contains the common functionality used internally by the module,
 * and shall provide interface between the module and the application.
 *
 */

#ifndef GTZC_GTZC_H
#define GTZC_GTZC_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include "Gtzc_Port.h"                      /* Module public interface        */
/* ============================= TYPEDEFS =================================== */

/** \brief Type used to store a count of blocks, of super-blocks or of granules */
typedef uint32_t gtzc_Cnt_t;


/** \brief Window of a memory protected by the module (SRAM or watermark controlled memory) */
typedef struct
{
    gtzc_Address_t BaseNs;   /**< First address of the window in the nonsecure alias                 */
    gtzc_Address_t BaseS;    /**< First address of the window in the secure alias                    */
    gtzc_Size_t    Size;     /**< Size of the window in bytes                                       */
    gtzc_Size_t    Granule;  /**< Granularity of the protection in bytes (block size, watermark unit) */
}   gtzc_MemWindow_t;

/* ========================= SYMBOLIC CONSTANTS ============================= */

/** \brief Number of the blocks which form one super-block of the MPCBB (one SECCFGR / PRIVCFGR register) */
#define GTZC_SUPERBLOCK_BLOCK_CNT            ( 32u )

/** \brief Granularity of the watermark regions of the external memories in bytes (128 Kbytes) */
#define GTZC_REGION_GRANULE_EXT_BYTE         ( 0x20000u )

/** \brief Granularity of the watermark region of the backup SRAM in bytes */
#define GTZC_REGION_GRANULE_BKPSRAM_BYTE     ( 32u )

/** \brief Size of the window of an external memory seen by the watermark controller in bytes (256 Mbytes) */
#define GTZC_REGION_WINDOW_EXT_BYTE          ( 0x10000000u )

/* ========================= EXPORTED MACROS ================================ */

/* ========================= EXPORTED VARIABLES ============================= */

/* ======================== EXPORTED FUNCTIONS ============================== */

#ifdef __cplusplus
}
#endif

#endif /* GTZC_GTZC_H */
