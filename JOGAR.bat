@echo off
rem JOGAR.bat - dois cliques e o jogo abre. Tudo vem SO desta pasta (exe, arte, mapas); nunca de outra pasta. 
setlocal EnableExtensions
set "HERE=%~dp0"
if "%HERE:~-1%"=="\" set "HERE=%HERE:~0,-1%"
set "ART=%~dp0build"
rem SO o Sandbox.exe, nunca outro (o usuario, 01/12/2026: "eu quero o sandbox de sempre sem porra de versoes variadas so existe
rem uma versao"). Nenhum agente aponta o JOGAR para uma copia com outro nome.
set "EXE=%ART%\release\bin\Sandbox.exe"
cd /d "%HERE%"

if not exist "%EXE%" (
  echo Falta %EXE%
  goto :fim
)

set "GROUND=%ART%\ground\ground-v93-restored-missing-terrain.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v92-watchtower-foundations-ceiling.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v91-watchtower-underground-matched.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v90-watchtower-mountain-grounds.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v89-cemiterio-watchtower-panoramas-v01.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v87-watchtower-floors-v01.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v86-wisp18-watchtower-ceilings.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v85-planta-carnivora-panorama-v01.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v84-elysyanground.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v83-elysiana-testmap.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v82-farol-chao-v02.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v81-torre-madeira-v01.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v80-farol-panorama-alpha-v01.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v77-random-encounters-v01.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v78-cemetery-makeover-v01.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v76-ashen-panorama.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v75-ashen.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v74.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v69.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v68.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v67.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v66.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v65.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v64.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v61.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v60.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v59.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v58.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v57.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v56.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v55.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v54.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v53.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v52.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v51.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v50.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v49.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v48.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v47.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v46.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v45.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v44.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v43.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v42.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v41.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v40.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v38.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v37.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v36.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v35.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v34.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v33.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v32.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v31.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v30.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v29.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v28.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v27.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v26.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v25.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v24.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v23.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v22.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v21.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v20.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v19.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v18.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v17.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v16.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v15.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v14.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v13.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v12.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v11.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v10.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v9.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v8.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v7.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v6.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v5.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v4.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v3.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground-v2.pak"
if not exist "%GROUND%" set "GROUND=%ART%\ground\ground.pak"
set "MESHES=%ART%\meshes\props-v52.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v51.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v50.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v49.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v48.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v47.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v46.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v45.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v44.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v43.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v42.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v41.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v40.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v39.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v38.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-wisp-boss-v01.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v37.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v36.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v35.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v34.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v33.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v32.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v17.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v16.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v15.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v14.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v13.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v12.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v11.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v10.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v9.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v8.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v6.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v5.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v4.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v3.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props-v2.pak"
if not exist "%MESHES%" set "MESHES=%ART%\meshes\props.pak"
set "MESHES_EXTRA=%ART%\meshes\material-overhaul-v03-with-ashen-trees-v01.pak"
set "MESHES_TREES=%ART%\meshes\ashen-trees-v01.pak"
rem battle.pak = o pacote de sprites atual (cada mudanca de sprite e cozinhada nele)
rem battle-new.pak = um pacote cozinhado com o jogo aberto (o battle.pak preso): entra no lugar dele aqui e o anterior vai embora
rem (o usuario, 2026-11-21: nada de guardar pacotes antigos; eram 54 copias, 204,6 GB)
if exist "%ART%\sprites\battle-new.pak" move /y "%ART%\sprites\battle-new.pak" "%ART%\sprites\battle.pak" >nul
set "SPRITES=%ART%\sprites\battle.pak"
set "HEROES="
if exist "%ART%\scenes\roster.json" set "HEROES=--heroes %ART%\scenes\roster.json"

for %%P in ("%GROUND%" "%SPRITES%" "%MESHES%" "%MESHES_EXTRA%" "%MESHES_TREES%" "%ART%\scenes" "%HERE%\content\maps\ember" "%HERE%\content\assets" "%HERE%\content\data\battle-rules.json") do (
  if not exist %%P (
    echo Falta %%~P
    echo Tire uma foto desta tela e mande para o Claude.
    goto :fim
  )
)

rem O log: JOGAR-log.txt; se outro programa o prende (aberto / mapeado, o Windows nao deixa reescrever), outro arquivo,
rem senao o jogo nem abre (06/11/2026).
set "LOG=%HERE%\JOGAR-log.txt"
(break > "%LOG%") 2>nul || set "LOG=%HERE%\JOGAR-log-2.txt"
(break > "%LOG%") 2>nul || set "LOG=%TEMP%\JOGAR-log.txt"
rem TEMPORARIO (18/11/2026): o jogo anota no log o que as pecas 3D ainda esperam (Wisp Forest travada). Tirar depois.
set "EMBER_STREAM_CHECK=1"
echo Abrindo o Ember...
rem Prioridade acima do normal (01/12/2026: com os cortes de sprite usando a CPU toda, o jogo ficava parado em "preparando os
rem graficos"): o jogo passa na frente dos trabalhos de fundo enquanto esta aberto; nenhum deles para.
start "" /B /WAIT /ABOVENORMAL "%EXE%" --title --ground "%GROUND%" --sprites "%SPRITES%" --meshes "%MESHES%" --meshes-extra "%MESHES_EXTRA%" --scenes "%ART%\scenes" --maps "%HERE%\content\maps\ember" --game-assets "%HERE%\content\assets" %HEROES% > "%LOG%" 2>&1
set "RUNERR=%ERRORLEVEL%"
if not "%RUNERR%"=="0" (
  echo.
  echo O jogo fechou com erro ^(codigo %RUNERR%^). Ultimas linhas:
  powershell -NoProfile -Command "Get-Content '%LOG%' -Tail 25"
  echo Tire uma foto desta tela e mande para o Claude.
  goto :fim
)
exit /b 0

:fim
echo.
pause
exit /b 1
