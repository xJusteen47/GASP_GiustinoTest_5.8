<#
.SYNOPSIS
  Archivia su Google Drive (Google One dell'owner) le catture vecchie dei worktree e gli output
  ComfyUI vecchi, e libera il disco C: solo dopo che l'upload e' verificato.

.DESCRIPTION
  Regola completa: docs/notes/archivio-drive.md. In breve, quattro fasi:

    Stato     (default) elenca cosa e' archiviabile e lo stato del manifest. Non scrive niente.
    Archivia  per ogni cartella di cattura in <worktree>\Saved\<Nome> ferma da almeno -GiorniMin
              giorni crea uno zip (store, senza compressione) direttamente nella cartella Drive
              GASP_Archivio\catture\<AAAA-MM>\, ne calcola l'MD5 e lo scrive nel manifest.
              Gli output ComfyUI piu' vecchi di -GiorniComfy vanno in un unico zip in
              GASP_Archivio\comfyui\. Non cancella niente.
    Segna     segna come verificati gli zip passati con -Nomi, DOPO che un thread ha controllato
              sul Drive vero (connettore Google Drive) che il file esiste con la stessa dimensione.
              Drive per desktop in modalita' streaming non dice da solo quando l'upload e' finito:
              per questo la verifica e' sul Drive, non sul disco G:.
    Pulisci   cancella la sorgente locale solo delle righe verificate, e solo se la sorgente e'
              ancora identica a quando e' stata archiviata (stesso numero di file e stessi byte).
              Con -Prova mostra cosa farebbe senza cancellare.

  Non tocca mai: DDC, Intermediate, Binaries, Content, worktree interi, input ComfyUI,
  le cartelle di servizio di Saved (Logs, Config, Backups, ...). Il manifest locale sta in
  <Unreal Projects>\_archivio-drive\manifest.csv, con una copia nella cartella Drive.

.EXAMPLE
  .\Tools\CI\Archivia-Catture.ps1                       # stato
  .\Tools\CI\Archivia-Catture.ps1 -Fase Archivia
  .\Tools\CI\Archivia-Catture.ps1 -Fase Segna -Nomi ue59__HitboxTune.zip,o3w0g9__AdsPIE.zip
  .\Tools\CI\Archivia-Catture.ps1 -Fase Pulisci -Prova
#>
[CmdletBinding()]
param(
    [ValidateSet('Stato', 'Archivia', 'Segna', 'Pulisci')]
    [string]$Fase = 'Stato',
    [int]$GiorniMin = 3,
    [int]$GiorniComfy = 14,
    [int]$MinMB = 200,
    [string]$DriveRoot,
    [string]$ProjectsRoot = (Join-Path $env:USERPROFILE 'Documents\Unreal Projects'),
    [string]$ComfyOutput = (Join-Path $env:LOCALAPPDATA 'Comfy-Desktop\ComfyUI-Shared\output'),
    [string[]]$Nomi,
    [switch]$Prova
)
$ErrorActionPreference = 'Stop'

# Cartelle di Saved che non sono catture: non si archiviano mai.
$NonCatture = @('Logs', 'Config', 'Autosaves', 'Crashes', 'UnrealBuildTool', 'UE_MCP_Bridge',
    'ToolsetDevManifests', 'Backups', 'CharacterCreator', 'CharacterKits', 'Notes', 'AnimPipeline',
    'Collections', 'SourceControl', 'TestHub', 'Screenshots', 'ShaderDebugInfo', 'StagedBuilds',
    'Cooked', 'MaterialStats', 'Profiling', 'ArchivioDrive', 'SaveGames')

$ManifestDir = Join-Path $ProjectsRoot '_archivio-drive'
$Manifest = Join-Path $ManifestDir 'manifest.csv'

function Find-DriveRoot {
    if ($DriveRoot) { return $DriveRoot }
    # DriveInfo vede anche le lettere montate dopo l'avvio della shell (Get-PSDrive no).
    foreach ($d in [IO.DriveInfo]::GetDrives() | Where-Object IsReady) {
        foreach ($n in 'Il mio Drive', 'My Drive') {
            $p = Join-Path $d.RootDirectory.FullName $n
            if (Test-Path -LiteralPath $p) { return $p }
        }
    }
    return $null
}

function Get-Footprint([string]$Path) {
    $f = Get-ChildItem -LiteralPath $Path -Recurse -File -Force -ErrorAction SilentlyContinue
    $last = ($f | Sort-Object LastWriteTime -Descending | Select-Object -First 1).LastWriteTime
    [pscustomobject]@{ Files = @($f).Count; Bytes = [int64](($f | Measure-Object Length -Sum).Sum); Last = $last }
}

function Read-Manifest {
    if (Test-Path -LiteralPath $Manifest) { return @(Import-Csv -LiteralPath $Manifest) }
    return @()
}

function Write-Manifest($rows, $driveDir) {
    New-Item -ItemType Directory -Force -Path $ManifestDir | Out-Null
    $rows | Export-Csv -LiteralPath $Manifest -NoTypeInformation -Encoding UTF8
    if ($driveDir -and (Test-Path -LiteralPath $driveDir)) {
        Copy-Item -LiteralPath $Manifest -Destination (Join-Path $driveDir 'manifest.csv') -Force
    }
}

function Get-Candidates {
    $cut = (Get-Date).AddDays(-$GiorniMin)
    $out = @()
    Get-ChildItem -LiteralPath $ProjectsRoot -Directory -Filter 'GASP_Giustino2*' | ForEach-Object {
        $saved = Join-Path $_.FullName 'Saved'
        if (-not (Test-Path -LiteralPath $saved)) { return }
        $wt = ($_.Name -replace '^GASP_Giustino2_?', '')
        if (-not $wt) { $wt = 'main' }
        Get-ChildItem -LiteralPath $saved -Directory | Where-Object { $NonCatture -notcontains $_.Name } | ForEach-Object {
            $fp = Get-Footprint $_.FullName
            if ($fp.Files -eq 0 -or -not $fp.Last -or $fp.Last -gt $cut -or $fp.Bytes -lt $MinMB * 1MB) { return }
            $out += [pscustomobject]@{ Nome = "${wt}__$($_.Name).zip"; Sorgente = $_.FullName; Tipo = 'cattura'; Files = $fp.Files; Bytes = $fp.Bytes; Last = $fp.Last }
        }
    }
    return $out
}

$drive = Find-DriveRoot
$archRoot = if ($drive) { Join-Path $drive 'GASP_Archivio' } else { $null }
$rows = @(Read-Manifest)

switch ($Fase) {
    'Stato' {
        Write-Host "Drive: $(if ($drive) { $drive } else { 'NON TROVATO (Drive per desktop non installato o non connesso)' })"
        Write-Host "C: liberi: $([math]::Round((Get-PSDrive C).Free / 1GB, 1)) GB"
        $done = $rows | ForEach-Object { $_.Sorgente }
        $cand = Get-Candidates | Where-Object { $done -notcontains $_.Sorgente }
        Write-Host "`nArchiviabili (ferme da almeno $GiorniMin giorni, almeno $MinMB MB):"
        $cand | Sort-Object Bytes -Descending | Format-Table Nome, @{n = 'GB'; e = { [math]::Round($_.Bytes / 1GB, 1) } }, Files, Last -AutoSize | Out-Host
        Write-Host "Totale: $([math]::Round((($cand | Measure-Object Bytes -Sum).Sum) / 1GB, 1)) GB"
        if ($rows.Count) {
            Write-Host "`nManifest:"
            $rows | Format-Table Nome, @{n = 'GB'; e = { [math]::Round([int64]$_.BytesZip / 1GB, 1) } }, Verificato, Pulito -AutoSize | Out-Host
        }
    }

    'Archivia' {
        if (-not $drive) { throw 'Cartella Drive non trovata: installa Drive per desktop e accedi (vedi docs/notes/archivio-drive.md).' }
        $done = $rows | ForEach-Object { $_.Sorgente }
        $cand = @(Get-Candidates | Where-Object { $done -notcontains $_.Sorgente })

        # Output ComfyUI vecchi: un solo zip per giro, mai gli input.
        if (Test-Path -LiteralPath $ComfyOutput) {
            $cutC = (Get-Date).AddDays(-$GiorniComfy)
            $old = @(Get-ChildItem -LiteralPath $ComfyOutput -Recurse -File | Where-Object { $_.LastWriteTime -lt $cutC })
            if ($old.Count) {
                $stage = Join-Path $ManifestDir ("comfy_" + (Get-Date -Format 'yyyyMMdd'))
                $cand += [pscustomobject]@{ Nome = "comfyui-output__$(Get-Date -Format 'yyyy-MM-dd').zip"; Sorgente = $stage; Tipo = 'comfy'; Files = $old.Count; Bytes = [int64](($old | Measure-Object Length -Sum).Sum); Last = $null; Lista = $old }
            }
        }

        foreach ($c in $cand) {
            $sub = if ($c.Tipo -eq 'comfy') { 'comfyui' } else { Join-Path 'catture' (Get-Date -Format 'yyyy-MM') }
            $dir = Join-Path $archRoot $sub
            New-Item -ItemType Directory -Force -Path $dir | Out-Null
            $zip = Join-Path $dir $c.Nome
            Write-Host "Archivio $($c.Nome) ($([math]::Round($c.Bytes / 1GB, 1)) GB, $($c.Files) file) -> $zip"
            if ($Prova) { continue }

            if ($c.Tipo -eq 'comfy') {
                # Sposta i file vecchi in una cartella di appoggio con la stessa struttura, poi zip.
                foreach ($f in $c.Lista) {
                    $rel = $f.FullName.Substring($ComfyOutput.Length).TrimStart('\')
                    $dst = Join-Path $c.Sorgente $rel
                    New-Item -ItemType Directory -Force -Path (Split-Path $dst) | Out-Null
                    Copy-Item -LiteralPath $f.FullName -Destination $dst
                }
                $parent = $c.Sorgente; $leaf = '.'
            } else {
                $parent = Split-Path $c.Sorgente; $leaf = Split-Path $c.Sorgente -Leaf
            }
            & tar.exe -a -c -f $zip --options 'zip:compression=store' -C $parent $leaf
            if ($LASTEXITCODE -ne 0) { Write-Warning "tar fallito per $($c.Nome): salto"; continue }
            $zi = Get-Item -LiteralPath $zip
            $md5 = (Get-FileHash -LiteralPath $zip -Algorithm MD5).Hash.ToLower()
            $rows = @($rows) + [pscustomobject]@{
                Nome = $c.Nome; Tipo = $c.Tipo; Sorgente = $c.Sorgente; ZipDrive = $zip
                Files = $c.Files; BytesSorgente = $c.Bytes; BytesZip = $zi.Length; MD5Zip = $md5
                Archiviato = (Get-Date -Format 's'); Verificato = ''; Pulito = ''
                ComfyFiles = if ($c.Tipo -eq 'comfy') { ($c.Lista.FullName -join '|') } else { '' }
            }
            Write-Manifest $rows $archRoot
        }
        Write-Host "`nFatto. Ora la verifica sul Drive (connettore Google Drive: titolo e dimensione), poi -Fase Segna -Nomi ..."
    }

    'Segna' {
        if (-not $Nomi) { throw 'Passa -Nomi con gli zip verificati sul Drive.' }
        foreach ($r in $rows) { if ($Nomi -contains $r.Nome -and -not $r.Verificato) { $r.Verificato = (Get-Date -Format 's'); Write-Host "Verificato: $($r.Nome)" } }
        Write-Manifest $rows $archRoot
    }

    'Pulisci' {
        $before = (Get-PSDrive C).Free
        foreach ($r in $rows | Where-Object { $_.Verificato -and -not $_.Pulito }) {
            if ($r.Tipo -eq 'comfy') {
                $files = $r.ComfyFiles -split '\|' | Where-Object { $_ -and (Test-Path -LiteralPath $_) }
                Write-Host "Pulisco $($r.Nome): $($files.Count) output ComfyUI + appoggio"
                if (-not $Prova) {
                    $files | ForEach-Object { Remove-Item -LiteralPath $_ -Force }
                    if (Test-Path -LiteralPath $r.Sorgente) { Remove-Item -LiteralPath $r.Sorgente -Recurse -Force }
                    $r.Pulito = (Get-Date -Format 's')
                }
                continue
            }
            if (-not (Test-Path -LiteralPath $r.Sorgente)) { $r.Pulito = 'assente'; continue }
            $fp = Get-Footprint $r.Sorgente
            if ($fp.Files -ne [int]$r.Files -or $fp.Bytes -ne [int64]$r.BytesSorgente) {
                Write-Warning "$($r.Nome): la sorgente e' cambiata dopo l'archivio, non la cancello. Riarchiviala."
                continue
            }
            # Niente junction dentro una cattura: se ce n'e' una, ci si ferma.
            if (Get-ChildItem -LiteralPath $r.Sorgente -Recurse -Force -Attributes ReparsePoint -ErrorAction SilentlyContinue) {
                Write-Warning "$($r.Nome): contiene junction o link, non la cancello."
                continue
            }
            Write-Host "Pulisco $($r.Sorgente) ($([math]::Round([int64]$r.BytesSorgente / 1GB, 1)) GB)"
            if (-not $Prova) {
                Remove-Item -LiteralPath $r.Sorgente -Recurse -Force
                $r.Pulito = (Get-Date -Format 's')
            }
        }
        if (-not $Prova) { Write-Manifest $rows $archRoot }
        Write-Host "Liberati $([math]::Round(((Get-PSDrive C).Free - $before) / 1GB, 1)) GB. C: liberi: $([math]::Round((Get-PSDrive C).Free / 1GB, 1)) GB"
    }
}
