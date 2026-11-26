# Build CSConfig host binaries and in-tree CMake package configs directly inside ${CMAKE_BINARY_DIR}/tools.

function(csconfig_ensure_host)
  find_program(_dotnet dotnet REQUIRED)

  set(_csconfig_root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
  get_filename_component(_tools_root "${_csconfig_root}/.." REALPATH)

  file(GLOB _engine_files CONFIGURE_DEPENDS
    "${_tools_root}/DeviceTree/*.cs"
    "${_csconfig_root}/AuthorCompiler/*.cs"
    "${_csconfig_root}/AuthorCompiler/*.csproj"
    "${_csconfig_root}/Convert/ApplicationMenus.cs"
    "${_csconfig_root}/Convert/SidecarSourceMap.cs"
    "${_csconfig_root}/ProjectInit/Project.cmake.in"
    "${_csconfig_root}/Runtime/*.cs"
    "${_csconfig_root}/Runtime/*.csproj"
    "${_csconfig_root}/Wpf/*.cs"
    "${_csconfig_root}/Wpf/*.csproj"
    "${_csconfig_root}/Wpf/*.xaml")
  list(SORT _engine_files)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_engine_files})

  set(_hash_input "CSConfigLocalHostV3\n${_csconfig_root}\n")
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
  set(_runtime_bin "${_host_dir}/bin/CSConfig.Runtime/release")
  set(_wpf_bin "${_host_dir}/bin/CSConfig.Wpf/release")
  set(_runtime_exe "${_runtime_bin}/CSConfig.Runtime${_exe_ext}")
  set(_wpf_exe "${_wpf_bin}/CSConfig.Wpf${_exe_ext}")

  set(_saved_sha "")
  if(EXISTS "${_stamp}")
    file(READ "${_stamp}" _saved_sha)
    string(STRIP "${_saved_sha}" _saved_sha)
  endif()

  if(NOT _saved_sha STREQUAL _engine_sha OR NOT EXISTS "${_runtime_exe}" OR NOT EXISTS "${_wpf_exe}")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
    file(LOCK "${CMAKE_BINARY_DIR}/tools/.csconfig-host.lock" GUARD FUNCTION TIMEOUT 180)
    set(_saved_sha "")
    if(EXISTS "${_stamp}")
      file(READ "${_stamp}" _saved_sha)
      string(STRIP "${_saved_sha}" _saved_sha)
    endif()
    if(NOT _saved_sha STREQUAL _engine_sha OR NOT EXISTS "${_runtime_exe}" OR NOT EXISTS "${_wpf_exe}")
      execute_process(
        COMMAND "${_dotnet}" build "${_csconfig_root}/Wpf/CSConfig.Wpf.csproj"
                -c Release --artifacts-path "${_host_dir}" --nologo -v:q
        ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)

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
          foreach(_rt_dir IN ITEMS "${_runtime_bin}" "${_wpf_bin}")
            execute_process(
              COMMAND "${_cg_exe}" "${_rt_dir}/CSConfig.Runtime.dll" -O --compilebubblegenerics
                      -o "${_rt_dir}/CSConfig.Runtime.r2r.dll"
                      -r "${_rt_dir}/*.dll" -r "${_net_dir}/*.dll"
              RESULT_VARIABLE _r2r_rc OUTPUT_QUIET ERROR_QUIET)
            if(_r2r_rc EQUAL 0 AND EXISTS "${_rt_dir}/CSConfig.Runtime.r2r.dll")
              file(RENAME "${_rt_dir}/CSConfig.Runtime.r2r.dll" "${_rt_dir}/CSConfig.Runtime.dll")
            endif()
          endforeach()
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

      file(WRITE "${_stamp}" "${_engine_sha}\n")
    endif()
  endif()

  set(CSCONFIG_HOST_DIR "${_host_dir}" PARENT_SCOPE)
  set(CSCONFIG_RUNTIME_EXE "${_runtime_exe}" PARENT_SCOPE)
  set(CSCONFIG_WPF_EXE "${_wpf_exe}" PARENT_SCOPE)
  set(CSCONFIG_RUNTIME_DLL "${_runtime_bin}/CSConfig.Runtime.dll" PARENT_SCOPE)
  set(CSCONFIG_WPF_DLL "${_wpf_bin}/CSConfig.Wpf.dll" PARENT_SCOPE)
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
                -S "${_repo_abs}/modules/ICS/boards/ics-stm32h723zg/package"
                -B "${_pkg_dir}/board"
                "-DNuttxSDK_DIR:PATH=${_pkg_dir}/sdk" -Wno-dev
        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
      file(WRITE "${_pkg_stamp}" "${_pkg_sha}\n")
    endif()
  endif()

  set(CSCONFIG_INTREE_SDK_DIR "${_pkg_dir}/sdk" PARENT_SCOPE)
  set(CSCONFIG_INTREE_SOC_DIR "${_pkg_dir}/soc" PARENT_SCOPE)
  set(CSCONFIG_INTREE_BOARD_DIR "${_pkg_dir}/board" PARENT_SCOPE)
endfunction()
