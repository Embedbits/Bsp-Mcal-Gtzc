#======================== Unit tests configuration ============================#
# Unit tests of Gtzc module. Registered in module CMakeLists.txt by
# UnitTesting_AddPath() and created by UnitTesting_Generate() in "UnitTest"
# build (see EmBi_Platform/CMake/UnitTesting/README.md).
#
# The same test source is built twice: "Gtzc" is the nonsecure state build
# (the project builds), "GtzcSecure" is the secure state build (the compiler
# defines __ARM_FEATURE_CMSE as 3, the module uses the secure register
# aliases and the secure only functions are reachable). The STM32H503 has no
# TrustZone, its secure state build is not available.

get_filename_component(GTZC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
get_filename_component(MCAL_DIR "${GTZC_DIR}/.." ABSOLUTE)

UnitTesting_Add_Test(
    NAME            Gtzc
    TEST_SOURCE     Test_Gtzc.c
    UUT_SOURCES     ${GTZC_DIR}/Gtzc.c
                    ${GTZC_DIR}/Gtzc_Reg.c
    MOCK_HEADERS    ${MCAL_DIR}/Rcc/Rcc_Port.h
                    ${MCAL_DIR}/Nvic/Nvic_Port.h
                    ${MCAL_DIR}/Flash/Flash_Port.h
    INCLUDE_DIRS    ${GTZC_DIR}
                    ${MCAL_DIR}/Rcc
                    ${MCAL_DIR}/Nvic
                    ${MCAL_DIR}/Flash
    LINK_LIBS       ut_RegMem                           # Registers in host memory
                    ut_CmsisHost                        # CMSIS core intrinsics on host
    FORCE_INCLUDES  ${UNIT_TESTING_CMSIS_HOST_HEADER}   # Replaces cmsis_gcc.h
    HOST_LIBS       Ral_Lib                             # ST LL compiled for host
    COVERAGE_EXCLUDE ".*/Ral/.*"
)

if(NOT TARGET_MCU MATCHES "^STM32H503")
    UnitTesting_Add_Test(
        NAME            GtzcSecure
        TEST_SOURCE     Test_Gtzc.c
        UUT_SOURCES     ${GTZC_DIR}/Gtzc.c
                        ${GTZC_DIR}/Gtzc_Reg.c
        MOCK_HEADERS    ${MCAL_DIR}/Rcc/Rcc_Port.h
                        ${MCAL_DIR}/Nvic/Nvic_Port.h
                        ${MCAL_DIR}/Flash/Flash_Port.h
        INCLUDE_DIRS    ${GTZC_DIR}
                        ${MCAL_DIR}/Rcc
                        ${MCAL_DIR}/Nvic
                        ${MCAL_DIR}/Flash
        DEFINITIONS     __ARM_FEATURE_CMSE=3
        LINK_LIBS       ut_RegMem                           # Registers in host memory
                        ut_CmsisHost                        # CMSIS core intrinsics on host
        FORCE_INCLUDES  ${UNIT_TESTING_CMSIS_HOST_HEADER}   # Replaces cmsis_gcc.h
        HOST_LIBS       Ral_Lib                             # ST LL compiled for host
        COVERAGE_EXCLUDE ".*/Ral/.*"
    )
endif()
