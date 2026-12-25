#requires -Version 7.0
BeforeAll {
    # This checks where the notices are installed; PackageTexts.Tests.ps1 looks for them in the packages.
    Import-Module (Join-Path $PSScriptRoot '..\..\..\third_party\ANTfrastructure\windows\scripts\tests\TestHarness.psm1') `
      -Function Assert-Throws -ErrorAction Stop
    function Assert-LinkedCodeCheck([string]$CPack, [string]$Wheel) {
      if ($CPack -notmatch 'accelerantgine_check_linked_notices\(\s*native\s') { throw 'No check of the code linked into the packages' }
      if ($Wheel -notmatch 'accelerantgine_check_linked_notices\(\s*wheel\s') { throw 'No check of the code linked into the binding' }
    }
    function Assert-CmakeNoticeWiring([string]$CPack, [string]$Wheel) {
      $closure = $CPack.IndexOf('kataglyphis_install_linux_closure(')
      $linux = $CPack.IndexOf('accelerantgine_install_linux_notices(SEARCH ${_closure_search})')
      $windows = $CPack.IndexOf('accelerantgine_install_windows_notices()')
      $cpack = $CPack.IndexOf('include(CPack)')
      if ($closure -lt 0 -or $linux -le $closure -or $windows -lt 0 -or $cpack -le [Math]::Max($linux, $windows)) {
        throw 'Notices must install after the closure and before CPack'
      }
      if (-not $Wheel.Contains('accelerantgine_install_wheel_notices(python_bindings)')) { throw 'The wheel lacks its notices' }
    }
}

Describe 'Third-party notice wiring' {
  BeforeAll {
      $script:cpack = Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\..\..\cmake\CPackOptions.cmake') -Raw
      $script:wheel = Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\..\..\Bindings\python\CMakeLists.txt') -Raw
  }

  It 'installs the notices after the closure, before CPack, and into the wheel' {
    Assert-CmakeNoticeWiring -CPack $script:cpack -Wheel $script:wheel
    $early = $script:cpack.Replace('accelerantgine_install_linux_notices(SEARCH ${_closure_search})', '')
    $early = $early.Replace('include(ThirdPartyNotices)', "include(ThirdPartyNotices)`naccelerantgine_install_linux_notices(SEARCH `${_closure_search})")
    Assert-Throws -Body { Assert-CmakeNoticeWiring -CPack $early -Wheel $script:wheel } -MessagePattern 'after the closure'
    Assert-Throws -Body { Assert-CmakeNoticeWiring -CPack $script:cpack -Wheel '' } -MessagePattern 'wheel'
  }

  It 'checks the code linked into the packages and into the binding' {
    Assert-LinkedCodeCheck -CPack $script:cpack -Wheel $script:wheel
    Assert-Throws -Body { Assert-LinkedCodeCheck -CPack '' -Wheel $script:wheel } -MessagePattern 'into the packages'
    Assert-Throws -Body { Assert-LinkedCodeCheck -CPack $script:cpack -Wheel '' } -MessagePattern 'into the binding'
  }
}
