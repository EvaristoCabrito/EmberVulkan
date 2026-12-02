# run_all.ps1 - every pending sprite task of the project, in ONE window, everything live (the user, 2026-11-26 11 AM).
# Start it with:  Start-Process powershell -ArgumentList "-NoExit", "-ExecutionPolicy", "Bypass", "-File", ".\run_all.ps1"
# Rules: one window; every command runs here in this console (no child windows, no background jobs); Python unbuffered (-u); a banner
# before each command; a timer per step and per command; the first non-zero exit code stops the run (the window stays open).
# Every matte (video_matte.py) skips the frames it already wrote, so a rerun carries on where it stopped.
# -From N: start at step N (the steps before it are done; every matte skips the frames it already wrote).
# -Threads: the matte's CPU threads. The user, 2026-11-26 3:10 PM, after the PC restarted under the load: "not so much at max speed
# anymore, we pushed too hard", then "12 núcleos, só não rodar tudo ao mesmo tempo": 12, one job at a time, and the whole queue (every command it starts inherits it) at below-normal priority.
param([int]$From = 1, [int]$Threads = 12, [string]$Lane = 'all')
Set-Location $PSScriptRoot
try { $Host.UI.RawUI.WindowTitle = "run_all.ps1 - fila de sprites" } catch {}
try { (Get-Process -Id $PID).PriorityClass = 'BelowNormal' } catch {}
$env:MATTE_THREADS = "$Threads"   # the mattes the steps' own scripts start (neera, radiant, seamless-cut) use the same count
# keep the PC from sleeping while this runs (it slept at 4:46 AM and the work stopped)
Add-Type -Namespace Win -Name Power -MemberDefinition '[DllImport("kernel32.dll")] public static extern uint SetThreadExecutionState(uint f);'
[void][Win.Power]::SetThreadExecutionState([uint32]"0x80000001")

$R = $PSScriptRoot
$V = "build\video-cut"
$Matte = "tools\scripts\sprites\video_matte.py"   # AGENTS.md step 1: 12 CPU threads, CPU, one at a time

function M($video, $out, $first, $last, $crop) {
  $a = @('python', '-u', '-I', $Matte, $video, "$V\$out", "$first", "$last", '--threads', "$Threads", '--device', 'cpu')
  if ($crop) { $a += @('--crop', $crop) }
  return ,$a
}
function P($script, $step) { $a = @('python', '-u', '-I', "$V\$script"); if ($step) { $a += $step }; return ,$a }
function Pick($dir, $pattern) {   # a video by the start of its name (the names carry generated suffixes)
  $f = Get-ChildItem -LiteralPath $dir -File -Filter *.mp4 | Where-Object { $_.Name -like $pattern } | Select-Object -First 1
  if ($f) { return $f.FullName } else { return "$dir\$pattern (NAO ENCONTRADO)" }
}

$GH = "$R\Attachments\Garan\Human Form"
$NV = "$R\Attachments\NeeraVeo"
$MU = "$R\Attachments\Monsters\EmberMushroom"
$CT = "$R\Attachments\Monsters\CaveTroll"
$PL = "$R\Attachments\Monsters\Planta"
$SK = "$R\Attachments\Monsters\Skeleton Warrior"
$AL = "$R\Attachments\Monsters\Armored Lancer"
$MO = "$R\Attachments\Monsters"
# one heavy job at a time: before each command, wait while any other matte, cut or cook runs on the PC (another chat's)
function Busy {
  @(Get-CimInstance Win32_Process | Where-Object { $_.ProcessId -ne $PID -and (($_.Name -eq 'python.exe' -and
      $_.CommandLine -match 'video_matte\.py|video_sprite\.py|after-matte\.py|max-loops\.py|seamless-cut\.py|cook-once\.py') -or $_.Name -eq 'Cooker.exe') }).Count -gt 0
}
# TWO LANES (the user, 2026-11-28: "lets try running one of each at the same time today and see what happens"): while
# build\video-cut\two-lanes.flag exists, one copy of this queue started with -Lane mattes runs only the mattes, in order, and the normal
# copy runs everything else: a cut waits only for other cuts / cooks, never for a matte; a matte waits only for another matte (the lock
# file below, so two mattes never run together); a matte already finished (every alpha frame of its range on disk) is passed at once,
# so the normal copy never waits for a matte it does not need. Without the flag: one heavy job at a time, as before.
$TwoLanes = Test-Path "$R\$V\two-lanes.flag"
$MatteLock = "$R\$V\matte.lock"
function IsMatte($cmd) { return ($cmd[0] -eq 'lancer-extra') -or ($cmd -contains $Matte) }
function MatteDone($cmd) {
  if ($cmd[0] -ne 'python' -or $cmd.Count -lt 8) { return $false }
  $out = $cmd[5]; $a = [int]$cmd[6]; $z = [int]$cmd[7]
  for ($f = $a; $f -le $z; $f++) { if (-not (Test-Path ("$R\$out\alpha-{0:D4}.png" -f $f))) { return $false } }
  return $true
}
function CutBusy {
  @(Get-CimInstance Win32_Process | Where-Object { $_.ProcessId -ne $PID -and (($_.Name -eq 'python.exe' -and
      $_.CommandLine -match 'video_sprite\.py|after-matte\.py|max-loops\.py|seamless-cut\.py|cook-once\.py') -or $_.Name -eq 'Cooker.exe') }).Count -gt 0
}
function MatteBusy {
  @(Get-CimInstance Win32_Process | Where-Object { $_.ProcessId -ne $PID -and $_.Name -eq 'python.exe' -and $_.CommandLine -match 'video_matte\.py' }).Count -gt 0
}
function TakeMatteLock {
  while ($true) {
    if (Test-Path $MatteLock) {  # a lock left by a queue that is gone (the PC restarted) is taken over
      $owner = [int](Get-Content $MatteLock -ErrorAction SilentlyContinue | Select-Object -First 1)
      if ($owner -and -not (Get-Process -Id $owner -ErrorAction SilentlyContinue)) { Remove-Item $MatteLock -Force -ErrorAction SilentlyContinue }
    }
    try { $fs = [System.IO.File]::Open($MatteLock, 'CreateNew', 'Write'); $b = [Text.Encoding]::ASCII.GetBytes("$PID"); $fs.Write($b, 0, $b.Length); $fs.Close()
          if (-not (MatteBusy)) { return }; Remove-Item $MatteLock -Force } catch {}
    Start-Sleep -Seconds 20
  }
}
$six = 'spec', 'cut', 'clean', 'apply', 'cook', 'previews'

$Steps = @(
  @{ Defer = $true; Name = "Garam: os dois recortes que faltam (feitico da lua e dano), dos quadros ja salvos"; Commands = @(
      (M "$GH\GaramMoonlightCasting.mp4" 'garran-human\moonlight-cast' 0 142 '110,0,1840,1080'),
      (M "$GH\GaramHitReact.mp4" 'garran-human\hit-react' 0 93 '456,0,1460,1080')) },
  @{ Defer = $true; Name = "Garam: corte e versoes do jogo (spec, Alta, Media, Leve, Cinematica, aplicar; a cozinha e a COZINHA 1)"; Commands = @(
      (P 'garam-after-matte.py' 'spec'), (P 'garam-after-matte.py' 'cut'), (P 'garam-after-matte.py' 'strides'),
      (P 'garam-after-matte.py' 'overrides'), (P 'garam-after-matte.py' 'apply')) },
  @{ Defer = $true; Name = "Garam: imagens de conferencia"; Commands = @(,(P 'garam-after-matte.py' 'previews')) },
  @{ Defer = $true; Name = "Neera logo depois do Garam: o recorte que falta (andar para a direita, 0-239), o preparo do corte e a entrada no jogo (a cozinha e a COZINHA 1)"; Commands = @(
      (M "$NV\NeeraRight.mp4" 'neera\right' 0 239 '572,0,1421,1080'), (P 'neera-after-matte.py' 'prep'), (P 'neera-after-matte.py' 'finish')) },
  @{ Defer = $true; Name = "Andares longos de todas as unidades (a fila da sessao dos andares, de onde parou)"; Commands = @(,(P 'seamless-cut.py' $null)) },
  @{ Defer = $false; Name = "COZINHA 1: Garam, Neera e os andares juntos, uma vez so"; Commands = @(,(P 'cook-once.py' $null)) },
  @{ Defer = $true; Name = "Cogumelo de Brasa do zero: os dois recortes que faltam, corte, jogo e cozinha"; Commands = @(
      (M "$MU\EmberMushroomWalk.mp4" 'ember-mushroom-r\walk' 0 143 '200,46,1044,720'),
      (M "$MU\EmberMushroomHitReaqctandFalldontusethisound.mp4" 'ember-mushroom-r\hit-fall' 0 239 '182,0,1097,720'),
      (P 'mushroom-r-after-matte.py' 'all')) },
  @{ Defer = $true; Name = "Troll da caverna: idle e dano novos (recortes, corte, jogo, cozinha, previas)"; Commands = (@(
      (M "$CT\Cave_troll_predatory_combat_idle_fd8fd755_1080p.mp4" 'cave-troll-r\idle' 0 142 '400,0,1480,1080'),
      (M "$CT\Cave_troll_heavy_hit_reaction_81ef635a_1080p.mp4" 'cave-troll-r\hit' 21 93 '380,0,1480,1080')) + @($six | ForEach-Object { ,(P 'troll-r-after-matte.py' $_) })) },
  @{ Defer = $true; Name = "Cavalo: idle novo (recorte, corte, jogo, cozinha, previas)"; Commands = (@(
      ,(M "$R\Attachments\Monsters\Horse\HorseIdle.mp4" 'horse-r\idle' 0 143 '137,0,1223,720')) + @($six | ForEach-Object { ,(P 'horse-r-after-matte.py' $_) })) },
  @{ Defer = $true; Name = "Vanguarda de Brasa no padrao (corte, jogo, cozinha, previas)"; Commands = @($six | ForEach-Object { ,(P 'vanguard-r-after-matte.py' $_) }) },
  @{ Defer = $true; Name = "Sahagin no padrao: o resto (limpeza, jogo, previas; o corte ja feito)"; Commands = @('clean', 'apply', 'cook', 'previews' | ForEach-Object { ,(P 'sahagin-r-after-matte.py' $_) }) },
  # the user, 2026-11-27: "todos os trabalhos de walk devem ter prioridade maxima na fila para terminar ASAP": every walk job first
  @{ Defer = $true; Name = "ANDARES: os 20 que pulam na emenda, com o maior laco sem pulo (Vespera, Birolhos, Troll, Zumbi, Salazar...)"; Commands = @(,(P 'walks-fix-2-after-matte.py' $null)) },
  @{ Defer = $true; Name = "Omnieye: os recortes novos (flutuar 1-143; subir e descer 0-51 de costas e 68-239 de frente, 52-67 fora)"; Commands = @(
      (M "$R\Attachments\Monsters\OmniEyeFloating.mp4" 'omnieye-r\float' 1 143 '254,0,1078,720'),
      (M "$R\Attachments\Monsters\OmieyeupandDownignorebetween2amd3.mp4" 'omnieye-r\updown' 0 51 '160,0,1096,714'),
      (M "$R\Attachments\Monsters\OmieyeupandDownignorebetween2amd3.mp4" 'omnieye-r\updown' 68 239 '160,0,1096,714')) },
  @{ Defer = $true; Name = "Besouro Gigante, Rastreador das Cinzas e Cavalo subir-descer; Besouro das Profundezas: os 3 videos"; Commands = @(
      (M "$MO\BettleUpandDown.mp4" 'updown\giant-beetle' 0 239 '190,0,1102,720'),
      (M "$MO\Rastreador das Cinzas UPandDown.mp4" 'updown\ashes-crawler' 0 239 '268,58,1012,720'),
      (M "$MO\HorseUpandDown.mp4" 'updown\horse' 0 239 '458,0,792,720'),
      (M (Pick "$MO\Beetle" "DeepGroundBettleMonster_performing_combat*") 'deepground-beetle-r\combat' 0 239 '210,0,1698,1048'),
      (M (Pick "$MO\Beetle" "DeepGroundBeetleQuadruped_walking_and_falling*") 'deepground-beetle-r\walk-fall' 0 239 '128,140,1764,1080'),
      (M "$MO\UpDown\DeepBeetleUpDown.mp4" 'deepground-beetle-r\updown' 0 239 '192,0,1072,720')) },
  @{ Defer = $true; Name = "Armored Lancer (unidade nova): os 5 recortes, e inteiro qualquer outro video que estiver na pasta dele"; Commands = @(
      (M (Pick $AL "Armored_lancer_holding_polearm_s*") 'armored-lancer\idle' 0 143 '206,0,1002,720'),
      (M (Pick $AL "Armored_lancer_executing_polearm*") 'armored-lancer\attack' 0 143 '96,0,1130,720'),
      (M (Pick $AL "Armored_lancer_executing_special*") 'armored-lancer\special' 0 143 $null),
      (M (Pick $AL "Armored_lancer_marching_in_place*") 'armored-lancer\updown' 0 239 '178,0,996,720'),
      (M (Pick $AL "Armored_lancer_marching_left_right*") 'armored-lancer\leftright' 0 239 '290,0,890,720'),
      @('lancer-extra')) },
  @{ Defer = $true; Name = "Skeleton Warrior (unidade nova): os 5 recortes"; Commands = @(
      (M (Pick $SK "Skeleton_warrior_melee_and_spell*") 'skeleton-warrior\melee-spell' 0 239 '102,0,1280,720'),
      (M "$SK\Skeleton_warrior_hit_and_collapse_e162b473.mp4" 'skeleton-warrior\hit-fall' 0 239 '144,0,1100,720'),
      (M "$SK\Skeleton_warrior_walking_left_edf5aa32.mp4" 'skeleton-warrior\walk-left' 0 143 '174,0,1088,720'),
      (M "$SK\Skeleton_warrior_walking_right_51a618d4.mp4" 'skeleton-warrior\walk-right' 0 143 '132,0,1084,720'),
      (M (Pick $SK "Skeleton_warrior_walking_animati*") 'skeleton-warrior\updown' 0 239 '222,0,986,720')) },
  @{ Defer = $true; Name = "Omnieye: corte e jogo"; Commands = @(,(P 'omnieye-r-after-matte.py' 'all')) },
  @{ Defer = $true; Name = "Besouro Gigante, Rastreador das Cinzas e Cavalo: corte do subir-descer e jogo"; Commands = @(,(P 'updown-r-after-matte.py' 'all')) },
  @{ Defer = $true; Name = "Besouro das Profundezas: corte e jogo"; Commands = @(,(P 'deepground-beetle-r-after-matte.py' 'all')) },
  @{ Defer = $true; Name = "Armored Lancer: corte e jogo"; Commands = @(,(P 'armored-lancer-r-after-matte.py' 'all')) },
  @{ Defer = $true; Name = "Skeleton Warrior: corte e jogo (Alta, Media, Leve, Cinematica, aplicar)"; Commands = @(,(P 'skeleton-warrior-r-after-matte.py' 'all')) },
  @{ Defer = $true; Name = "Vespera com a cor nova (corte, jogo, cozinha, previas)"; Commands = @('cut', 'apply', 'cook', 'previews' | ForEach-Object { ,(P 'vespera-after-matte.py' $_) }) },
  @{ Defer = $true; Name = "Planta e Broto do zero: os 9 recortes, corte, jogo e cozinha"; Commands = @(
      (M (Pick $PL "Carnivorous_plant_animation_loop*") 'carnivorous-plant\idle' 0 142 $null),
      (M (Pick $PL "Carnivorous_plant_performing_ten*") 'carnivorous-plant\atk' 0 142 $null),
      (M (Pick $PL "Carnivorous_plant_releases_toxic*") 'carnivorous-plant\cast' 0 142 $null),
      (M (Pick $PL "Carnivorous_plant_hit_and_death*") 'carnivorous-plant\hitdeath' 0 239 $null),
      (M (Pick "$PL\Sapling" "Sapling Idle*") 'sapling\idle' 0 142 $null),
      (M (Pick "$PL\Sapling" "Sapling_walking_and_attacking*") 'sapling\walkatk' 0 239 $null),
      (M (Pick "$PL\Sapling" "Sapling Upand Down*") 'sapling\updown' 0 239 $null),
      (M (Pick "$PL\Sapling" "Sapling_poisonous_sap_vapor*") 'sapling\cast' 0 93 $null),
      (M (Pick "$PL\Sapling" "Sapling_reaction_and_death*") 'sapling\hitdeath' 0 239 $null),
      (P 'planta-sapling-after-matte.py' @('both', 'all'))) },
  @{ Defer = $true; Name = "Familiar Radiante do zero: corte e jogo (recortes ja prontos; bolhas, transparencia e visor conferidos antes)"; Commands = @(,(P 'radiant-r-after-matte.py' 'all')) },
  @{ Defer = $false; Name = "COZINHA UNICA dos monstros e do resto: o pacote do jogo com tudo o que foi aplicado acima, uma vez so"; Commands = @(,(P 'cook-once.py' $null)) }
)

$total = $Steps.Count
$all = [System.Diagnostics.Stopwatch]::StartNew()
Write-Host ("FILA DE SPRITES: {0} passos   inicio {1}" -f $total, (Get-Date -Format "h:mm:ss tt")) -ForegroundColor Cyan
for ($i = 0; $i -lt $total; $i++) { Write-Host ("  {0,2}. {1}" -f ($i + 1), $Steps[$i].Name) -ForegroundColor Cyan }
if ($From -gt 1) { Write-Host ("Recomeco no passo {0} (os passos antes dele ja estao prontos)" -f $From) -ForegroundColor Cyan }
for ($i = [Math]::Max(0, $From - 1); $i -lt $total; $i++) {
  $step = $Steps[$i]
  # the Garam cooks right after his own steps (the user: "quero ver o garam as soon as possible"); every later unit's cook waits for the
  # one cook at the end ("acumular trabalho, fazer no final de uma vez")
  if ($step.Defer) { $env:SPRITES_DEFER_COOK = "1" } else { Remove-Item Env:SPRITES_DEFER_COOK -ErrorAction SilentlyContinue }
  $sw = [System.Diagnostics.Stopwatch]::StartNew()
  Write-Host ""
  Write-Host ("=" * 110) -ForegroundColor Cyan
  Write-Host ("PASSO {0} de {1}   {2}   (fila rodando ha {3:hh\:mm\:ss})" -f ($i + 1), $total, (Get-Date -Format "h:mm:ss tt"), $all.Elapsed) -ForegroundColor Cyan
  Write-Host ("  {0}" -f $step.Name) -ForegroundColor Cyan
  Write-Host ("=" * 110) -ForegroundColor Cyan
  $k = 0
  foreach ($cmd in $step.Commands) {
    $k++
    $exe = $cmd[0]; $rest = @($cmd[1..($cmd.Count - 1)])
    # a cut whose script is not written yet: wait for it, never fail
    if ($exe -eq 'python' -and $rest.Count -ge 3 -and $rest[2] -like "$V\*" -and -not (Test-Path (Join-Path $R $rest[2]))) {
      Write-Host ("[{0}] esperando o script {1} (ainda nao escrito)" -f (Get-Date -Format "h:mm:ss tt"), $rest[2]) -ForegroundColor Yellow
      while (-not (Test-Path (Join-Path $R $rest[2]))) { Start-Sleep -Seconds 60 }
    }
    $locked = $false
    if ($TwoLanes) {
      $isM = IsMatte $cmd
      if ($Lane -eq 'mattes' -and -not $isM) { continue }  # the matte lane: only mattes
      if ($isM -and (MatteDone $cmd)) { Write-Host ("[{0}] recorte ja pronto: {1}" -f (Get-Date -Format "h:mm:ss tt"), $cmd[5]) -ForegroundColor Green; continue }
      if ($isM) {
        if (MatteBusy) { Write-Host ("[{0}] esperando: outro recorte esta rodando" -f (Get-Date -Format "h:mm:ss tt")) -ForegroundColor Yellow }
        TakeMatteLock; $locked = $true
      } elseif (CutBusy) {
        Write-Host ("[{0}] esperando: outro corte ou cozinha esta rodando" -f (Get-Date -Format "h:mm:ss tt")) -ForegroundColor Yellow
        while (CutBusy) { Start-Sleep -Seconds 30 }
      }
    } elseif (Busy) {
      Write-Host ("[{0}] esperando: outro recorte, corte ou cozinha esta rodando" -f (Get-Date -Format "h:mm:ss tt")) -ForegroundColor Yellow
      while (Busy) { Start-Sleep -Seconds 30 }
    }
    Write-Host ""
    Write-Host ("[{0}] passo {1}.{2} de {3}:  {4}" -f (Get-Date -Format "h:mm:ss tt"), ($i + 1), $k, $step.Commands.Count, ($cmd -join ' ')) -ForegroundColor Yellow
    $c = [System.Diagnostics.Stopwatch]::StartNew()
    if ($exe -eq 'lancer-extra') {
      # any other video in the Lanceiro's folder (his hit and fall, if the user put it there): matted whole, no crop
      $code = 0
      foreach ($f in Get-ChildItem -LiteralPath $AL -Filter *.mp4) {
        if ($f.Name -like 'Armored_lancer_holding_polearm_s*' -or $f.Name -like 'Armored_lancer_executing_polearm*' -or $f.Name -like 'Armored_lancer_executing_special*' -or
            $f.Name -like 'Armored_lancer_marching_in_place*' -or $f.Name -like 'Armored_lancer_marching_left_right*') { continue }
        $n = [int](& ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 $f.FullName)
        $name = ($f.BaseName -replace '[^A-Za-z0-9]+', '-').Trim('-').ToLower()
        $m = M $f.FullName "armored-lancer\$name" 0 ($n - 1) $null
        & $m[0] @($m[1..($m.Count - 1)])
        if ($LASTEXITCODE -ne 0) { $code = $LASTEXITCODE; break }
      }
    } else {
      & $exe @rest
      $code = $LASTEXITCODE
      # one more try a minute later (2026-11-29: the Omnieye's cut and the Birolho Legs' copies failed writing a spec with a passing
      # "Errno 22", the file whole and writable a minute later; a real error fails again and stops the queue as before)
      if ($code -ne 0) {
        Write-Host ("[{0}] falhou (codigo {1}): tentando de novo em 1 minuto" -f (Get-Date -Format "h:mm:ss tt"), $code) -ForegroundColor Yellow
        Start-Sleep -Seconds 60
        & $exe @rest
        $code = $LASTEXITCODE
      }
    }
    if ($locked) { Remove-Item $MatteLock -Force -ErrorAction SilentlyContinue }
    $c.Stop()
    if ($code -ne 0) {
      Write-Host ""
      Write-Host ("!" * 110) -ForegroundColor Red
      Write-Host ("FALHOU: passo {0}.{1} de {2}  -  codigo de saida {3}  -  {4}" -f ($i + 1), $k, $total, $code, (Get-Date -Format "h:mm:ss tt")) -ForegroundColor Red
      Write-Host ("  {0}" -f ($cmd -join ' ')) -ForegroundColor Red
      Write-Host ("!" * 110) -ForegroundColor Red
      exit $code
    }
    Write-Host ("  ok em {0:hh\:mm\:ss}" -f $c.Elapsed) -ForegroundColor Green
  }
  $sw.Stop()
  Write-Host ("PASSO {0} de {1} PRONTO em {2:hh\:mm\:ss}  ({3})" -f ($i + 1), $total, $sw.Elapsed, (Get-Date -Format "h:mm:ss tt")) -ForegroundColor Green
}
$all.Stop()
Write-Host ""
Write-Host ("TUDO PRONTO em {0:hh\:mm\:ss}  ({1})" -f $all.Elapsed, (Get-Date -Format "h:mm:ss tt")) -ForegroundColor Green
