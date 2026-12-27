@echo off
setlocal
cd /d "%~dp0.."
if not defined VITASDK (
 echo Set VITASDK to the Windows VitaSDK root before building.
 exit /b 1
)
set "PATH=%VITASDK%\bin;%PATH%"
if not exist build\psv mkdir build\psv
if not exist build\v0.9.0-alpha.1 mkdir build\v0.9.0-alpha.1
arm-vita-eabi-gcc -std=gnu11 -Wall -Wextra -Werror -O2 -nostartfiles -mcpu=cortex-a9 -mthumb-interwork -Wl,-q,-Ttext-segment=0x0 -o build/psv/input.elf plugin/input.c -ltaihenModuleUtils_stub -ltaihenForKernel_stub -lSceSysmemForDriver_stub -lSceThreadmgrForDriver_stub -lSceCpuForDriver_stub -lSceUdcdForDriver_stub -lSceCtrlForDriver_stub -lSceKernelSuspendForDriver_stub -lSceSysclibForDriver_stub -lSceIofilemgrForDriver_stub
if errorlevel 1 exit /b 1
vita-elf-create -e plugin/exports.yml build/psv/input.elf build/psv/input.velf
if errorlevel 1 exit /b 1
vita-make-fself -c build/psv/input.velf build/v0.9.0-alpha.1/VitaLinkInput.skprx
