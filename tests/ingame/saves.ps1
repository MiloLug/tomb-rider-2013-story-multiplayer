# Keeps the player's saves out of the tests. kept: a folder with copies of save files; live: the game's save folder.
# Steam's own list, remotecache.vdf, is left alone: Steam then takes a save put back for a newer one and uploads it.

# The kept copies whose live save differs or is gone.
function Compare-Saves($kept, $live) {
    foreach ($copy in Get-ChildItem $kept -Filter 'save*.dat' -ErrorAction SilentlyContinue) {
        $target = Join-Path $live $copy.Name
        if (-not (Test-Path $target) -or (Get-FileHash $target).Hash -ne (Get-FileHash $copy.FullName).Hash) { $copy }
    }
}

# Puts those back; returns their names.
function Restore-Saves($kept, $live) {
    foreach ($copy in Compare-Saves $kept $live) {
        $target = Join-Path $live $copy.Name
        [IO.File]::WriteAllBytes($target, [IO.File]::ReadAllBytes($copy.FullName))
        if ((Get-FileHash $target).Hash -ne (Get-FileHash $copy.FullName).Hash) { throw "$($copy.Name) could not be put back" }
        $copy.Name
    }
}

# True when the save was written, or lost, in the time of the run that left the file $unfinished.
function Test-RunWrote($save, $unfinished) {
    if (-not (Test-Path $unfinished)) { return $false }
    if (-not (Test-Path $save)) { return $true }
    $written = (Get-Item $save).LastWriteTime
    $written -ge (Get-Item $unfinished).LastWriteTime -and $written -le [datetime](Get-Content $unfinished -TotalCount 1)
}

# The files beside the saves, such as profile.dat, go back from the run's own backup when the run wrote them.
function Restore-Others($backup, $live, $unfinished) {
    foreach ($copy in Get-ChildItem $backup -Filter '*.dat' -ErrorAction SilentlyContinue | Where-Object Name -notlike 'save*') {
        $target = Join-Path $live $copy.Name
        if ((Test-Path $target) -and (Get-FileHash $target).Hash -eq (Get-FileHash $copy.FullName).Hash) { continue }
        if (-not (Test-RunWrote $target $unfinished)) { continue }
        [IO.File]::WriteAllBytes($target, [IO.File]::ReadAllBytes($copy.FullName))
        $copy.Name
    }
}

# Puts the player's kept save1.dat into slot 2 for one run; Restore-Saves $testKept puts slot 2 back.
# A free slot will not do: the game sees only the saves on Steam's list.
function Set-SaveCopy($playersKept, $testKept, $live) {
    if (-not (Test-Path (Join-Path $testKept 'save2.dat'))) { throw "no copy of slot 2 in $testKept to put back afterwards" }
    [IO.File]::WriteAllBytes((Join-Path $live 'save2.dat'), [IO.File]::ReadAllBytes((Join-Path $playersKept 'save1.dat')))
}
