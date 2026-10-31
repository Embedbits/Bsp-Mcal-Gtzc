#===================== Integration tests configuration ========================#
# Integration tests of Gtzc module on target (Nucleo board, no wiring). Registered in module
# CMakeLists.txt by IntegrationTesting_AddPath() and created by
# IntegrationTesting_Generate() in "IntegrationTest" build
# (see EmBi_Platform/CMake/IntegrationTesting/README.md).
#
# The test set is independent - target interface (entry point, initialization,
# fault handlers, system reset) is implemented by ItTarget_Gtzc.c and
# all libraries of the firmware are listed here.

# StartUp calls BspMain() - the entry point of the test firmware is provided by
# the test set (BspMain.h, ItTarget_Gtzc.c)
if(NOT TARGET BspMain_Lib)
    add_library(BspMain_Lib INTERFACE)
    target_include_directories(BspMain_Lib INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
endif()

IntegrationTesting_Add_Test(
    NAME            Gtzc
    TEST_SOURCE     ItTest_Gtzc.c
    SOURCES         ItTarget_Gtzc.c     # Target interface of the test set
    LINK_LIBS       StartUp_Lib         # Startup code (calls BspMain)
                    Nvic_Lib            # Fault handlers, system reset (ItTarget)
                    Rcc_Lib             # Controller clock (through the Gtzc module)
                    Flash_Lib           # TrustZone state read by Gtzc_Init
                    Gtzc_Lib
    TIMEOUT         60
)
