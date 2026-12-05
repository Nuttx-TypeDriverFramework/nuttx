# Build CSConfig host binaries and in-tree CMake package configs directly inside ${CMAKE_BINARY_DIR}/tools.

function(csconfig_ensure_host)
  find_program(_dotnet dotnet REQUIRED)

  set(_csconfig_root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
  get_filename_component(_tools_root "${_csconfig_root}/.." REALPATH)

  file(GLOB _engine_files CONFIGURE_DEPENDS
    "${_csconfig_root}/AuthorCompiler/*.cs"
    "${_csconfig_root}/AuthorCompiler/*.csproj"
    "${_csconfig_root}/Config/*.cs"
    "${_csconfig_root}/Config/*.csproj"
    "${_csconfig_root}/Config/Examples/Sum/CSConfig.cs"
    "${_csconfig_root}/Hardware/*.cs"
    "${_csconfig_root}/Hardware/*.csproj"
    "${_csconfig_root}/Codegen/*.cs"
    "${_csconfig_root}/Codegen/*.csproj"
    "${_csconfig_root}/Hosting/*.cs"
    "${_csconfig_root}/Hosting/*.csproj"
    "${_csconfig_root}/Cli/*.cs"
    "${_csconfig_root}/Cli/*.csproj"
    "${_csconfig_root}/Hosts/NuttX/*.cs"
    "${_csconfig_root}/Hosts/NuttX/Emitters/*.cs"
    "${_csconfig_root}/Hosts/NuttX/Families/*.cs"
    "${_csconfig_root}/Hosts/NuttX/Families/*/*.cs"
    "${_csconfig_root}/Hosts/NuttX/*.csproj"
    "${_csconfig_root}/Convert/ApplicationMenus.cs"
    "${_csconfig_root}/Convert/SidecarSourceMap.cs"
    "${_csconfig_root}/ProjectInit/Project.cmake.in"
    "${_csconfig_root}/Wpf/*.cs"
    "${_csconfig_root}/Wpf/*.csproj"
    "${_csconfig_root}/Wpf/*.xaml")
  list(SORT _engine_files)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_engine_files})

  set(_hash_input "CSConfigLocalHostV4\n${_csconfig_root}\n")
  foreach(_ef IN LISTS _engine_files)
    file(SHA256 "${_ef}" _ef_sha)
    file(RELATIVE_PATH _ef_rel "${_tools_root}" "${_ef}")
    string(APPEND _hash_input "${_ef_rel}:${_ef_sha}\n")
  endforeach()
  string(SHA256 _engine_sha "${_hash_input}")

  set(_host_dir "${CMAKE_BINARY_DIR}/tools/csconfig")
  set(_stamp "${_host_dir}/stamp.ok")
  if(WIN32)
    set(_exe_ext ".exe")
  else()
    set(_exe_ext "")
  endif()
  set(_cli_bin "${_host_dir}/bin/CSConfig.Cli/release")
  set(_wpf_bin "${_host_dir}/bin/CSConfig.Wpf/release")
  set(_nuttx_bin "${_host_dir}/bin/CSConfig.NuttX/release")
  set(_cli_exe "${_cli_bin}/CSConfig.Cli${_exe_ext}")
  set(_cli_dll "${_cli_bin}/CSConfig.Cli.dll")
  set(_wpf_exe "${_wpf_bin}/CSConfig.Wpf${_exe_ext}")
  set(_nuttx_dll "${_nuttx_bin}/CSConfig.NuttX.dll")
  set(_cli_nuttx_plugin "${_cli_bin}/hosts/nuttx/CSConfig.NuttX.dll")
  set(_wpf_nuttx_plugin "${_wpf_bin}/hosts/nuttx/CSConfig.NuttX.dll")

  set(_saved_sha "")
  if(EXISTS "${_stamp}")
    file(READ "${_stamp}" _saved_sha)
    string(STRIP "${_saved_sha}" _saved_sha)
  endif()

  if(NOT _saved_sha STREQUAL _engine_sha
     OR NOT EXISTS "${_cli_exe}"
     OR NOT EXISTS "${_wpf_exe}"
     OR NOT EXISTS "${_nuttx_dll}"
     OR NOT EXISTS "${_cli_nuttx_plugin}"
     OR NOT EXISTS "${_wpf_nuttx_plugin}")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
    file(LOCK "${CMAKE_BINARY_DIR}/tools/.csconfig-host.lock" GUARD FUNCTION TIMEOUT 180)
    set(_saved_sha "")
    if(EXISTS "${_stamp}")
      file(READ "${_stamp}" _saved_sha)
      string(STRIP "${_saved_sha}" _saved_sha)
    endif()
    if(NOT _saved_sha STREQUAL _engine_sha
       OR NOT EXISTS "${_cli_exe}"
       OR NOT EXISTS "${_wpf_exe}"
       OR NOT EXISTS "${_nuttx_dll}"
       OR NOT EXISTS "${_cli_nuttx_plugin}"
       OR NOT EXISTS "${_wpf_nuttx_plugin}")
      foreach(_host_proj IN ITEMS
          "${_csconfig_root}/Cli/CSConfig.Cli.csproj"
          "${_csconfig_root}/Wpf/CSConfig.Wpf.csproj"
          "${_csconfig_root}/Hosts/NuttX/CSConfig.NuttX.csproj")
        execute_process(
          COMMAND "${_dotnet}" build "${_host_proj}"
                  -c Release -m:1 --disable-build-servers
                  --artifacts-path "${_host_dir}" --nologo -v:q
          ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)
      endforeach()

      # Opportunistic offline ReadyToRun compilation if local crossgen2 is cached.
      if(WIN32 AND NOT "$ENV{USERPROFILE}" STREQUAL "")
        file(TO_CMAKE_PATH "$ENV{USERPROFILE}/.nuget/packages/microsoft.netcore.app.crossgen2.win-x64" _cg_pkg)
        get_filename_component(_dotnet_root "${_dotnet}" DIRECTORY)
        file(GLOB _cg_exes "${_cg_pkg}/10.*/tools/crossgen2.exe")
        file(GLOB _shared_net "${_dotnet_root}/shared/Microsoft.NETCore.App/10.*")
        file(GLOB _shared_wpf "${_dotnet_root}/shared/Microsoft.WindowsDesktop.App/10.*")
        if(_cg_exes AND _shared_net)
          list(SORT _cg_exes)
          list(POP_BACK _cg_exes _cg_exe)
          list(SORT _shared_net)
          list(POP_BACK _shared_net _net_dir)
          foreach(_cfg_dir IN ITEMS "${_cli_bin}" "${_wpf_bin}")
            execute_process(
              COMMAND "${_cg_exe}" "${_cfg_dir}/CSConfig.Config.dll" -O --compilebubblegenerics
                      -o "${_cfg_dir}/CSConfig.Config.r2r.dll"
                      -r "${_cfg_dir}/*.dll" -r "${_net_dir}/*.dll"
              RESULT_VARIABLE _r2r_rc OUTPUT_QUIET ERROR_QUIET)
            if(_r2r_rc EQUAL 0 AND EXISTS "${_cfg_dir}/CSConfig.Config.r2r.dll")
              file(RENAME "${_cfg_dir}/CSConfig.Config.r2r.dll" "${_cfg_dir}/CSConfig.Config.dll")
            endif()
          endforeach()
          execute_process(
            COMMAND "${_cg_exe}" "${_cli_dll}" -O --compilebubblegenerics
                    -o "${_cli_bin}/CSConfig.Cli.r2r.dll"
                    -r "${_cli_bin}/*.dll" -r "${_net_dir}/*.dll"
            RESULT_VARIABLE _cli_rc OUTPUT_QUIET ERROR_QUIET)
          if(_cli_rc EQUAL 0 AND EXISTS "${_cli_bin}/CSConfig.Cli.r2r.dll")
            file(RENAME "${_cli_bin}/CSConfig.Cli.r2r.dll" "${_cli_dll}")
          endif()
          execute_process(
            COMMAND "${_cg_exe}" "${_nuttx_dll}" -O --compilebubblegenerics
                    -o "${_nuttx_bin}/CSConfig.NuttX.r2r.dll"
                    -r "${_nuttx_bin}/*.dll" -r "${_net_dir}/*.dll"
            RESULT_VARIABLE _nuttx_rc OUTPUT_QUIET ERROR_QUIET)
          if(_nuttx_rc EQUAL 0 AND EXISTS "${_nuttx_bin}/CSConfig.NuttX.r2r.dll")
            file(RENAME "${_nuttx_bin}/CSConfig.NuttX.r2r.dll" "${_nuttx_dll}")
          endif()
          if(_shared_wpf)
            list(SORT _shared_wpf)
            list(POP_BACK _shared_wpf _wpf_dir)
            execute_process(
              COMMAND "${_cg_exe}" "${_wpf_bin}/CSConfig.Wpf.dll" -O --compilebubblegenerics
                      -o "${_wpf_bin}/CSConfig.Wpf.r2r.dll"
                      -r "${_wpf_bin}/*.dll" -r "${_net_dir}/*.dll" -r "${_wpf_dir}/*.dll"
              RESULT_VARIABLE _wpf_rc OUTPUT_QUIET ERROR_QUIET)
            if(_wpf_rc EQUAL 0 AND EXISTS "${_wpf_bin}/CSConfig.Wpf.r2r.dll")
              file(RENAME "${_wpf_bin}/CSConfig.Wpf.r2r.dll" "${_wpf_bin}/CSConfig.Wpf.dll")
            endif()
          endif()
        endif()
      endif()

      foreach(_plugin_host IN ITEMS "${_cli_bin}" "${_wpf_bin}")
        file(MAKE_DIRECTORY "${_plugin_host}/hosts/nuttx")
        file(COPY_FILE "${_nuttx_dll}" "${_plugin_host}/hosts/nuttx/CSConfig.NuttX.dll")
        if(EXISTS "${_nuttx_bin}/CSConfig.NuttX.deps.json")
          file(COPY_FILE "${_nuttx_bin}/CSConfig.NuttX.deps.json"
               "${_plugin_host}/hosts/nuttx/CSConfig.NuttX.deps.json")
        endif()
        if(EXISTS "${_nuttx_bin}/CSConfig.NuttX.pdb")
          file(COPY_FILE "${_nuttx_bin}/CSConfig.NuttX.pdb"
               "${_plugin_host}/hosts/nuttx/CSConfig.NuttX.pdb")
        endif()
      endforeach()

      if(WIN32)
        file(TO_NATIVE_PATH "${_cli_exe}" _cli_exe_native)
        file(WRITE "${_host_dir}/csconfig.cmd" "@echo off\r\n\"${_cli_exe_native}\" %*\r\n")
      else()
        file(WRITE "${_host_dir}/csconfig" "#!/usr/bin/env sh\nexec \"${_cli_exe}\" \"$@\"\n")
        file(CHMOD "${_host_dir}/csconfig" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
      endif()

      file(WRITE "${_stamp}" "${_engine_sha}\n")
    endif()
  endif()

  set(CSCONFIG_HOST_DIR "${_host_dir}" PARENT_SCOPE)
  set(CSCONFIG_CLI_EXE "${_cli_exe}" PARENT_SCOPE)
  set(CSCONFIG_CLI_DLL "${_cli_dll}" PARENT_SCOPE)
  set(CSCONFIG_WPF_EXE "${_wpf_exe}" PARENT_SCOPE)
  set(CSCONFIG_WPF_DLL "${_wpf_bin}/CSConfig.Wpf.dll" PARENT_SCOPE)
  set(CSCONFIG_NUTTX_DLL "${_nuttx_dll}" PARENT_SCOPE)
endfunction()

function(csconfig_ensure_in_tree_packages _repo_root)
  get_filename_component(_repo_abs "${_repo_root}" REALPATH)

  file(GLOB _pkg_inputs CONFIGURE_DEPENDS
    "${_repo_abs}/nuttx/tools/ModuleSdk/CMakeLists.txt"
    "${_repo_abs}/nuttx/tools/ModuleSdk/*.cmake"
    "${_repo_abs}/nuttx/tools/ModuleSdk/*.in"
    "${_repo_abs}/modules/ST/soc/stm32/h7/CMakeLists.txt"
    "${_repo_abs}/modules/ST/soc/stm32/h7/module.json"
    "${_repo_abs}/modules/ST/soc/stm32/h7/cmake/*.in"
    "${_repo_abs}/modules/Winbond/devices/w25qxx/CMakeLists.txt"
    "${_repo_abs}/modules/Winbond/devices/w25qxx/module.json"
    "${_repo_abs}/modules/Winbond/devices/w25qxx/cmake/*.in"
    "${_repo_abs}/modules/Motorcomm/devices/yt8512h/CMakeLists.txt"
    "${_repo_abs}/modules/Motorcomm/devices/yt8512h/module.json"
    "${_repo_abs}/modules/Motorcomm/devices/yt8512h/cmake/*.in"
    "${_repo_abs}/modules/ICS/boards/ics-stm32h723zg/module.json"
    "${_repo_abs}/modules/ICS/boards/ics-stm32h723zg/package/CMakeLists.txt"
    "${_repo_abs}/modules/ICS/boards/ics-stm32h723zg/package/*.in")
  list(SORT _pkg_inputs)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_pkg_inputs})

  set(_pkg_hash_in "InTreePkgsLocalV2\n${_repo_abs}\n${CMAKE_GENERATOR}\n")
  foreach(_pi IN LISTS _pkg_inputs)
    file(SHA256 "${_pi}" _pi_sha)
    file(RELATIVE_PATH _pi_rel "${_repo_abs}" "${_pi}")
    string(APPEND _pkg_hash_in "${_pi_rel}:${_pi_sha}\n")
  endforeach()
  string(SHA256 _pkg_sha "${_pkg_hash_in}")

  set(_pkg_dir "${CMAKE_BINARY_DIR}/tools/packages")
  set(_pkg_stamp "${_pkg_dir}/stamp.ok")

  set(_saved_pkg_sha "")
  if(EXISTS "${_pkg_stamp}")
    file(READ "${_pkg_stamp}" _saved_pkg_sha)
    string(STRIP "${_saved_pkg_sha}" _saved_pkg_sha)
  endif()

  if(NOT _saved_pkg_sha STREQUAL _pkg_sha)
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
    file(LOCK "${CMAKE_BINARY_DIR}/tools/.in-tree-pkgs.lock" GUARD FUNCTION TIMEOUT 180)
    set(_saved_pkg_sha "")
    if(EXISTS "${_pkg_stamp}")
      file(READ "${_pkg_stamp}" _saved_pkg_sha)
      string(STRIP "${_saved_pkg_sha}" _saved_pkg_sha)
    endif()
    if(NOT _saved_pkg_sha STREQUAL _pkg_sha)
      if(EXISTS "${_pkg_dir}")
        file(REMOVE_RECURSE "${_pkg_dir}")
      endif()
      execute_process(
        COMMAND "${CMAKE_COMMAND}" -G "${CMAKE_GENERATOR}"
                -S "${_repo_abs}/nuttx/tools/ModuleSdk"
                -B "${_pkg_dir}/sdk" -Wno-dev
        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
      execute_process(
        COMMAND "${CMAKE_COMMAND}" -G "${CMAKE_GENERATOR}"
                -S "${_repo_abs}/modules/ST/soc/stm32/h7"
                -B "${_pkg_dir}/soc"
                "-DNuttxSDK_DIR:PATH=${_pkg_dir}/sdk" -Wno-dev
        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
      execute_process(
        COMMAND "${CMAKE_COMMAND}" -G "${CMAKE_GENERATOR}"
                -S "${_repo_abs}/modules/Winbond/devices/w25qxx"
                -B "${_pkg_dir}/w25qxx"
                "-DNuttxSDK_DIR:PATH=${_pkg_dir}/sdk" -Wno-dev
        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
      execute_process(
        COMMAND "${CMAKE_COMMAND}" -G "${CMAKE_GENERATOR}"
                -S "${_repo_abs}/modules/Motorcomm/devices/yt8512h"
                -B "${_pkg_dir}/yt8512h"
                "-DNuttxSDK_DIR:PATH=${_pkg_dir}/sdk" -Wno-dev
        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
      execute_process(
        COMMAND "${CMAKE_COMMAND}" -G "${CMAKE_GENERATOR}"
                -S "${_repo_abs}/modules/ICS/boards/ics-stm32h723zg/package"
                -B "${_pkg_dir}/board"
                "-DNuttxSDK_DIR:PATH=${_pkg_dir}/sdk" -Wno-dev
        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
      file(WRITE "${_pkg_stamp}" "${_pkg_sha}\n")
    endif()
  endif()

  set(CSCONFIG_INTREE_SDK_DIR "${_pkg_dir}/sdk" PARENT_SCOPE)
  set(CSCONFIG_INTREE_SOC_DIR "${_pkg_dir}/soc" PARENT_SCOPE)
  set(CSCONFIG_INTREE_W25QXX_DIR "${_pkg_dir}/w25qxx" PARENT_SCOPE)
  set(CSCONFIG_INTREE_YT8512H_DIR "${_pkg_dir}/yt8512h" PARENT_SCOPE)
  set(CSCONFIG_INTREE_BOARD_DIR "${_pkg_dir}/board" PARENT_SCOPE)
endfunction()
