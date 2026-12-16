@echo off
echo Binding WinUSB driver for connected AVerMedia LGX (GC550) and LGX2 (GC551)...
"%~dp0wdi-simple.exe" -v 0x07ca -p 0x4710 -t 0 -m "AVerMedia" -n "AVerMedia LGX (GC550)"
"%~dp0wdi-simple.exe" -v 0x07ca -p 0x0551 -t 0 -m "AVerMedia" -n "AVerMedia LGX2 (GC551)"
echo Done. If your card was not plugged in, plug it in via USB 3.0 and run this script as Administrator.
pause
