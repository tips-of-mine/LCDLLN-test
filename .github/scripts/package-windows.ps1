# Helpers de packaging pour build-windows.yml (jobs parallèles client/editor/server).
# Factorise la collecte des artefacts, appelé via `. package-windows.ps1` puis
# les fonctions ci-dessous. Chaque job ne package que ce dont il a besoin.
#
# Principe : CMake déploie déjà les DLL runtime (glfw3, vulkan-1, libssl/libcrypto)
# À CÔTÉ de chaque exe (steps « deploying dependencies »). On copie donc l'exe + les
# DLL de son dossier, puis on ajoute les redistribuables MSVC + ucrt (que CMake ne
# déploie pas), et enfin les données/config selon le composant.

$ErrorActionPreference = "Stop"
$Artifacts = Join-Path $env:GITHUB_WORKSPACE "artifacts"

function Initialize-Artifacts {
    New-Item -ItemType Directory -Force -Path $Artifacts | Out-Null
}

# Copie les exécutables nommés (trouvés sous build/, hors vcpkg/Debug/tests) +
# les DLL déjà déployées par CMake dans le dossier de chaque exe.
function Copy-ArtifactExes {
    param([Parameter(Mandatory = $true)][string[]]$Names)
    Initialize-Artifacts
    foreach ($name in $Names) {
        $exe = Get-ChildItem -Recurse -Path "$env:GITHUB_WORKSPACE\build" -Filter $name -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -notlike "*\vcpkg\*" -and $_.FullName -notlike "*\Debug\*" -and $_.FullName -notlike "*\debug\*" } |
            Select-Object -First 1
        if (-not $exe) { throw "[package] Exécutable introuvable : $name" }
        Copy-Item $exe.FullName -Destination $Artifacts -Force
        # Symboles (PDB) : le filtre SEH du client s'en sert pour nommer fonction
        # et ligne dans le journal en cas de plantage.
        $pdb = [System.IO.Path]::ChangeExtension($exe.FullName, ".pdb")
        if (Test-Path $pdb) { Copy-Item $pdb -Destination $Artifacts -Force }
        # DLL runtime déployées par CMake à côté de l'exe.
        Get-ChildItem -Path $exe.DirectoryName -Filter *.dll -ErrorAction SilentlyContinue |
            Copy-Item -Destination $Artifacts -Force
        Write-Host "[package] exe : $($exe.FullName)"
    }
}

# Redistribuables MSVC + ucrt (non déployés par CMake) + filet de sécurité pour
# les DLL vcpkg (ssl/crypto/glfw/vulkan) au cas où un exe n'aurait rien à côté.
# Le switch -IncludeGraphics est accepté pour lisibilité mais les DLL graphiques
# sont copiées de toute façon (inoffensif pour le serveur).
function Copy-RuntimeDlls {
    param([switch]$IncludeGraphics)
    Initialize-Artifacts

    # MSVC redist (Release, x64) : la version la PLUS RÉCENTE du dossier Redist,
    # celle du compilateur. Un MSVCP140.dll plus ancien que les en-têtes de la STL
    # plante dès le premier verrouillage d'un std::mutex (VS 2022 17.10+).
    $vcRedistBase = "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Redist\MSVC"
    $vcRedistDirs = Get-ChildItem -Path $vcRedistBase -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^\d+\.\d+\.\d+$' } |
        Sort-Object { [version]$_.Name } -Descending
    foreach ($dll in @("MSVCP140.dll", "VCRUNTIME140.dll", "VCRUNTIME140_1.dll")) {
        $found = $null
        foreach ($dir in $vcRedistDirs) {
            $found = Get-ChildItem -Recurse -Path $dir.FullName -Filter $dll -ErrorAction SilentlyContinue |
                Where-Object { $_.FullName -like "*x64*" -and $_.FullName -notlike "*debug_nonredist*" -and $_.FullName -notlike "*onecore*" } |
                Select-Object -First 1
            if ($found) { break }
        }
        if ($found) {
            Copy-Item $found.FullName -Destination $Artifacts -Force
            Write-Host "[package] redist : $($found.FullName) ($($found.VersionInfo.FileVersion))"
        } else {
            Write-Warning "[package] redist introuvable : $dll"
        }
    }

    # ucrtbase (System32).
    $ucrt = "C:\Windows\System32\ucrtbase.dll"
    if (Test-Path $ucrt) { Copy-Item $ucrt -Destination $Artifacts -Force }

    # Filet de sécurité : DLL vcpkg (si absentes à côté de l'exe).
    $vcpkgBinCandidates = @(
        (Join-Path $env:VCPKG_ROOT "installed\$env:VCPKG_DEFAULT_TRIPLET\bin"),
        (Join-Path $env:GITHUB_WORKSPACE "build\vs2022-x64\vcpkg_installed\$env:VCPKG_DEFAULT_TRIPLET\bin"),
        (Join-Path $env:GITHUB_WORKSPACE "build\vs2022-x64\vcpkg_installed\x64-windows\bin"),
        # Preset CI windows-ninja-release (LAUNCHER.4).
        (Join-Path $env:GITHUB_WORKSPACE "build\win-ninja\vcpkg_installed\$env:VCPKG_DEFAULT_TRIPLET\bin"),
        (Join-Path $env:GITHUB_WORKSPACE "build\win-ninja\vcpkg_installed\x64-windows\bin")
    )
    $vcpkgDlls = @("libssl-3-x64.dll", "libcrypto-3-x64.dll", "glfw3.dll", "vulkan-1.dll")
    foreach ($bin in $vcpkgBinCandidates) {
        if (-not (Test-Path $bin)) { continue }
        foreach ($dll in $vcpkgDlls) {
            $src = Join-Path $bin $dll
            if ((Test-Path $src) -and -not (Test-Path (Join-Path $Artifacts $dll))) {
                Copy-Item $src -Destination $Artifacts -Force
            }
        }
    }
}

# Monde « royaumes » : génère dans game/data les cellules, les départs par race et
# la carte (tools/world_gen, sorties non versionnées). À appeler AVANT Copy-GameData.
# Échoue si l'exe est absent, s'il sort en erreur ou si les départs manquent
# (le shard refuserait de démarrer et le client n'aurait aucune cellule).
function Invoke-WorldGen {
    param([string]$World = "royaumes")
    $exe = Get-ChildItem -Recurse -Path "$env:GITHUB_WORKSPACE\build" -Filter "lcdlln_world_gen.exe" -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -notlike "*\vcpkg\*" -and $_.FullName -notlike "*\Debug\*" -and $_.FullName -notlike "*\debug\*" } |
        Select-Object -First 1
    if (-not $exe) { throw "[world_gen] lcdlln_world_gen.exe introuvable" }
    $content = Join-Path $env:GITHUB_WORKSPACE "game\data"
    & $exe.FullName --content $content --world $World
    if ($LASTEXITCODE -ne 0) { throw "[world_gen] échec (code $LASTEXITCODE)" }
    $starts = Join-Path $content "world\$World\start_locations.json"
    if (-not (Test-Path $starts)) { throw "[world_gen] $starts absent" }
    if (-not (Select-String -Path $starts -Pattern "generated_cells" -Quiet)) { throw "[world_gen] generated_cells absent de $starts" }
    Write-Host "[world_gen] monde '$World' généré dans $content"
}

# Fichiers lus seulement par le serveur : jamais livrés au joueur. Liste alignée sur
# SERVER_ONLY de tools/release/publish.py (le launcher les exclut aussi) :
# secret_places.json (v1.0.110 : gouffre, grottes des dragons, entrées ophidiennes),
# spawners.json, passages.json, sea_lines.json, portals.json, gathering_nodes.json
# (LAUNCHER.10 : aucun lecteur côté client, vérifié dans src/client et src/shared).
$ServerOnlyFiles = @("secret_places.json", "spawners.json", "passages.json", "sea_lines.json", "portals.json", "gathering_nodes.json", "instance_templates.json", "instance_entries.json", "jump_challenges.json", "mechanisms.json", "encounters.json", "quest_spots.json", "quest_routes.json", "operations.json", "blockers.json", "weather_climates.json")

# game/data (assets, shaders SPIR-V, icônes LFS) -> artifacts/game/data.
# -StripServerOnly (paquet du JEU) : retire les fichiers de $ServerOnlyFiles.
function Copy-GameData {
    param([switch]$StripServerOnly)
    Initialize-Artifacts
    $src = Join-Path $env:GITHUB_WORKSPACE "game\data"
    if (Test-Path $src) {
        $dst = Join-Path $Artifacts "game\data"
        Copy-Item -Recurse -Path $src -Destination $dst -Force
        if ($StripServerOnly) {
            foreach ($name in $ServerOnlyFiles) {
                Get-ChildItem -Path $dst -Recurse -File -Filter $name | ForEach-Object {
                    Remove-Item -LiteralPath $_.FullName -Force
                }
                $left = Get-ChildItem -Path $dst -Recurse -File -Filter $name
                if ($left) { throw "[package] $name encore présent dans le paquet client" }
            }
            Write-Host "[package] fichiers serveur retirés du paquet client : $($ServerOnlyFiles -join ', ')"
        }
    }
}

# Config côté client/éditeur : config.json racine + config/server.ini + build_hlod.bat.
function Copy-ClientConfig {
    Initialize-Artifacts
    $config = Join-Path $env:GITHUB_WORKSPACE "config.json"
    if (Test-Path $config) { Copy-Item $config -Destination $Artifacts -Force }
    Copy-ServerIni
    $buildHlod = Join-Path $env:GITHUB_WORKSPACE "build_hlod.bat"
    if (Test-Path $buildHlod) { Copy-Item $buildHlod -Destination $Artifacts -Force }
}

# Config côté serveur : config.json + config/server.ini.
function Copy-ServerConfig {
    Initialize-Artifacts
    $config = Join-Path $env:GITHUB_WORKSPACE "config.json"
    if (Test-Path $config) { Copy-Item $config -Destination $Artifacts -Force }
    Copy-ServerIni
}

# config/server.ini (endpoints master runtime) -> artifacts/config/.
function Copy-ServerIni {
    $serverIni = Join-Path $env:GITHUB_WORKSPACE "config\server.ini"
    if (Test-Path $serverIni) {
        New-Item -ItemType Directory -Force -Path (Join-Path $Artifacts "config") | Out-Null
        Copy-Item $serverIni -Destination (Join-Path $Artifacts "config") -Force
    }
}
