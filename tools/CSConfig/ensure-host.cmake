# Build CSConfig host binaries directly inside ${CMAKE_BINARY_DIR}/tools.

function(_csconfig_pick_latest_version_path OUT_VAR BASE_DIR MAJOR_VERSION)
  set(_suffix "")
  if(ARGC GREATER 3)
    set(_suffix "${ARGV3}")
  endif()

  set(_stable "")
  set(_prerelease "")
  file(GLOB _ver_dirs LIST_DIRECTORIES true "${BASE_DIR}/${MAJOR_VERSION}.*")
  foreach(_dir IN LISTS _ver_dirs)
    if(NOT IS_DIRECTORY "${_dir}")
      continue()
    endif()
    if(NOT _suffix STREQUAL "" AND NOT EXISTS "${_dir}/${_suffix}")
      continue()
    endif()
    get_filename_component(_ver "${_dir}" NAME)
    if(_ver MATCHES "^[0-9]+(\\.[0-9]+)+$")
      list(APPEND _stable "${_ver}")
    elseif(_ver MATCHES "^[0-9]+(\\.[0-9]+)+-")
      list(APPEND _prerelease "${_ver}")
    endif()
  endforeach()

  set(_picked "")
  if(_stable)
    list(SORT _stable COMPARE NATURAL)
    list(POP_BACK _stable _picked)
  elseif(_prerelease)
    list(SORT _prerelease COMPARE NATURAL)
    list(POP_BACK _prerelease _picked)
  endif()

  if(NOT _picked STREQUAL "")
    if(NOT _suffix STREQUAL "")
      set(${OUT_VAR} "${BASE_DIR}/${_picked}/${_suffix}" PARENT_SCOPE)
    else()
      set(${OUT_VAR} "${BASE_DIR}/${_picked}" PARENT_SCOPE)
    endif()
  else()
    set(${OUT_VAR} "" PARENT_SCOPE)
  endif()
endfunction()

function(_csconfig_try_r2r CG_EXE BIN_DIR DLL_NAME)
  set(_target_dll "${BIN_DIR}/${DLL_NAME}")
  set(_r2r_tmp "${_target_dll}.r2r.tmp")
  if(NOT EXISTS "${_target_dll}")
    return()
  endif()

  set(_ref_args -r "${BIN_DIR}/*.dll")
  foreach(_ref_dir IN LISTS ARGN)
    if(NOT _ref_dir STREQUAL "")
      list(APPEND _ref_args -r "${_ref_dir}/*.dll")
    endif()
  endforeach()

  file(REMOVE "${_r2r_tmp}")
  execute_process(
    COMMAND "${CG_EXE}" "${_target_dll}" -O --compilebubblegenerics
            -o "${_r2r_tmp}" ${_ref_args}
    RESULT_VARIABLE _r2r_rc OUTPUT_QUIET ERROR_QUIET)
  if(_r2r_rc EQUAL 0 AND EXISTS "${_r2r_tmp}")
    file(RENAME "${_r2r_tmp}" "${_target_dll}")
  else()
    file(REMOVE "${_r2r_tmp}")
  endif()
endfunction()

function(_csconfig_needs_rebuild OUT_VAR STAMP_FILE ENGINE_SHA)
  set(_saved_sha "")
  if(EXISTS "${STAMP_FILE}")
    file(READ "${STAMP_FILE}" _saved_sha)
    string(STRIP "${_saved_sha}" _saved_sha)
  endif()

  set(_needs FALSE)
  if(NOT _saved_sha STREQUAL ENGINE_SHA)
    set(_needs TRUE)
  else()
    foreach(_out_file IN LISTS ARGN)
      if(NOT EXISTS "${_out_file}")
        set(_needs TRUE)
        break()
      endif()
    endforeach()
  endif()

  set(${OUT_VAR} ${_needs} PARENT_SCOPE)
endfunction()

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
    "${_csconfig_root}/Hosts/NuttX/Emitters/*/*.cs"
    "${_csconfig_root}/Hosts/NuttX/Families/*.cs"
    "${_csconfig_root}/Hosts/NuttX/Families/*/*.cs"
    "${_csconfig_root}/Hosts/NuttX/*.csproj"
    "${_csconfig_root}/Convert/ApplicationMenus.cs"
    "${_csconfig_root}/Convert/SidecarSourceMap.cs")
  if(WIN32)
    file(GLOB _wpf_engine_files CONFIGURE_DEPENDS
      "${_csconfig_root}/Wpf/*.cs"
      "${_csconfig_root}/Wpf/*.csproj"
      "${_csconfig_root}/Wpf/*.xaml")
    list(APPEND _engine_files ${_wpf_engine_files})
  endif()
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
  set(_nuttx_bin "${_host_dir}/bin/CSConfig.NuttX/release")
  set(_cli_exe "${_cli_bin}/CSConfig.Cli${_exe_ext}")
  set(_cli_dll "${_cli_bin}/CSConfig.Cli.dll")
  set(_nuttx_dll "${_nuttx_bin}/CSConfig.NuttX.dll")
  set(_cli_nuttx_plugin "${_cli_bin}/hosts/nuttx/CSConfig.NuttX.dll")
  set(_wpf_bin "")
  set(_wpf_exe "")
  set(_wpf_dll "")
  set(_wpf_nuttx_plugin "")
  if(WIN32)
    set(_wpf_bin "${_host_dir}/bin/CSConfig.Wpf/release")
    set(_wpf_exe "${_wpf_bin}/CSConfig.Wpf${_exe_ext}")
    set(_wpf_dll "${_wpf_bin}/CSConfig.Wpf.dll")
    set(_wpf_nuttx_plugin "${_wpf_bin}/hosts/nuttx/CSConfig.NuttX.dll")
  endif()

  set(_required_outputs
    "${_cli_exe}"
    "${_nuttx_dll}"
    "${_cli_nuttx_plugin}")
  if(WIN32)
    list(APPEND _required_outputs "${_wpf_exe}" "${_wpf_nuttx_plugin}")
  endif()

  _csconfig_needs_rebuild(_needs_rebuild "${_stamp}" "${_engine_sha}" ${_required_outputs})

  if(_needs_rebuild)
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
    file(LOCK "${CMAKE_BINARY_DIR}/tools/.csconfig-host.lock" GUARD FUNCTION TIMEOUT 180)
    _csconfig_needs_rebuild(_needs_rebuild "${_stamp}" "${_engine_sha}" ${_required_outputs})
    if(_needs_rebuild)
      set(_host_projects
        "${_csconfig_root}/Cli/CSConfig.Cli.csproj")
      if(WIN32)
        list(APPEND _host_projects "${_csconfig_root}/Wpf/CSConfig.Wpf.csproj")
      endif()
      list(APPEND _host_projects "${_csconfig_root}/Hosts/NuttX/CSConfig.NuttX.csproj")

      foreach(_host_proj IN LISTS _host_projects)
        execute_process(
          COMMAND "${_dotnet}" build "${_host_proj}"
                  -c Release -m:1 --disable-build-servers
                  --artifacts-path "${_host_dir}" --nologo -v:q
          ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)
      endforeach()

      # Opportunistic offline ReadyToRun compilation if local crossgen2 is cached.
      set(_nuget_root "")
      string(STRIP "$ENV{NUGET_PACKAGES}" _env_nuget)
      if(NOT _env_nuget STREQUAL "")
        file(TO_CMAKE_PATH "${_env_nuget}" _nuget_root)
      elseif(WIN32 AND NOT "$ENV{USERPROFILE}" STREQUAL "")
        file(TO_CMAKE_PATH "$ENV{USERPROFILE}/.nuget/packages" _nuget_root)
      elseif(NOT "$ENV{HOME}" STREQUAL "")
        file(TO_CMAKE_PATH "$ENV{HOME}/.nuget/packages" _nuget_root)
      endif()

      set(_csconfig_host_rid "")
      if(WIN32)
        string(TOLOWER "${CMAKE_HOST_SYSTEM_PROCESSOR}" _csconfig_host_arch)
        if(_csconfig_host_arch MATCHES "^(amd64|x86_64|x64)$")
          set(_csconfig_host_rid "win-x64")
        elseif(_csconfig_host_arch MATCHES "^(arm64|aarch64)$")
          set(_csconfig_host_rid "win-arm64")
        endif()
      endif()

      set(_csconfig_tfm_major "")
      if(EXISTS "${_csconfig_root}/Cli/CSConfig.Cli.csproj")
        file(READ "${_csconfig_root}/Cli/CSConfig.Cli.csproj" _cli_csproj_text)
        if(_cli_csproj_text MATCHES "<TargetFramework>net([0-9]+)\\.[0-9]+</TargetFramework>")
          set(_csconfig_tfm_major "${CMAKE_MATCH_1}")
        endif()
      endif()

      if(WIN32 AND NOT _nuget_root STREQUAL "" AND NOT _csconfig_host_rid STREQUAL "" AND NOT _csconfig_tfm_major STREQUAL "")
        set(_cg_pkg "${_nuget_root}/microsoft.netcore.app.crossgen2.${_csconfig_host_rid}")
        get_filename_component(_dotnet_root "${_dotnet}" DIRECTORY)
        _csconfig_pick_latest_version_path(_cg_exe "${_cg_pkg}" "${_csconfig_tfm_major}" "tools/crossgen2.exe")
        _csconfig_pick_latest_version_path(_net_dir "${_dotnet_root}/shared/Microsoft.NETCore.App" "${_csconfig_tfm_major}")
        _csconfig_pick_latest_version_path(_wpf_dir "${_dotnet_root}/shared/Microsoft.WindowsDesktop.App" "${_csconfig_tfm_major}")
        if(_cg_exe AND _net_dir)
          foreach(_cfg_dir IN ITEMS "${_cli_bin}" "${_wpf_bin}")
            _csconfig_try_r2r("${_cg_exe}" "${_cfg_dir}" "CSConfig.Config.dll" "${_net_dir}")
          endforeach()
          _csconfig_try_r2r("${_cg_exe}" "${_cli_bin}" "CSConfig.Cli.dll" "${_net_dir}")
          _csconfig_try_r2r("${_cg_exe}" "${_nuttx_bin}" "CSConfig.NuttX.dll" "${_net_dir}")
          if(_wpf_dir)
            _csconfig_try_r2r("${_cg_exe}" "${_wpf_bin}" "CSConfig.Wpf.dll" "${_net_dir}" "${_wpf_dir}")
          endif()
        endif()
      endif()

      set(_plugin_hosts "${_cli_bin}")
      if(WIN32)
        list(APPEND _plugin_hosts "${_wpf_bin}")
      endif()
      foreach(_plugin_host IN LISTS _plugin_hosts)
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
  if(WIN32)
    set(CSCONFIG_WPF_EXE "${_wpf_exe}" PARENT_SCOPE)
    set(CSCONFIG_WPF_DLL "${_wpf_dll}" PARENT_SCOPE)
  else()
    set(CSCONFIG_WPF_EXE "" PARENT_SCOPE)
    set(CSCONFIG_WPF_DLL "" PARENT_SCOPE)
  endif()
  set(CSCONFIG_NUTTX_DLL "${_nuttx_dll}" PARENT_SCOPE)
endfunction()
