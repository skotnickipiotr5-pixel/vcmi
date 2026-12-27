@echo off
cd /d "%~dp0"
echo Symulator pojedynkow LotS - trwa, okno gry sie nie pokaze.
echo Postep: "%USERPROFILE%\Documents\My Games\vcmi-lots\logs\LotS_duels.txt"
"%~dp0VCMI_client.exe" --lots-duel "%~dp0lots-duel.json"
start "" notepad "%USERPROFILE%\Documents\My Games\vcmi-lots\logs\LotS_duels.txt"
