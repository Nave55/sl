param(
  [string]$Name,
  [string]$Out,
  [string]$Speed,
  [switch]$Release,
  [switch]$G3,
  [switch]$Build,
  [switch]$Help,
  [switch]$Verbose,
  [switch]$ShowCleanup
)

$cpp_loc = ".\$Name.cpp"
$exe_loc = "$Out\$Name.exe"
$cpp_vers = "-std=gnu++2d"
$flags = @("-O0", "-Wextra", "-Wall")
$debug_mode = "-DDEBUG"
$cleanup_mode = ($ShowCleanup) ? "-DSHOWCLEANUP" : ""

if ($Out -ne "") {
  if (-not (Test-Path -Path $Out -PathType Container)) {
    New-Item -Path $Out -ItemType Directory
  }
} else {
  $exe_loc = "$Name.exe"
}

if ($Speed -ne "") {
    $flags = @("-O$Speed")
}

if ($Release) {
  $debug_mode = "-DRELEASE"
  if ($Speed -eq "") {
   $flags = @("-O2") 
  }
}

if ($G3) { 
    $flags += "-g3" 
}

Clear-Host
if ($Help) {
  Write-Host "Options: -Name, -Release, -Build, -G3, -Verbose, -ShowCleanup"
} else {
  if ($Verbose) { 
    Write-Host "clang++ $cpp_loc $cpp_vers $flags $debug_mode $cleanup_mode -o $exe_loc" 
  }
  
  clang++ $cpp_loc $cpp_vers @flags $debug_mode $cleanup_mode -o $exe_loc 
  if (!$Build) {
    & ".\$($exe_loc)" 
  }
}
