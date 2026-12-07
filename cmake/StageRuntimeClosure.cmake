# SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
# SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
# Run with cmake -P after linking. Package roots are search locations,
# NOT sets of files to copy. Copy the recursive PE import closure only.
cmake_minimum_required(VERSION 3.25)
foreach(_required IN ITEMS ADECC_RUNTIME_EXECUTABLE ADECC_RUNTIME_OUTPUT_DIR
      ADECC_RUNTIME_ROOTS_FILE ADECC_RUNTIME_CONFIGURATION)
   if(NOT DEFINED ${_required} OR "${${_required}}" STREQUAL "")
      message(FATAL_ERROR "Missing runtime argument ${_required}")
   endif()
endforeach()
if(NOT WIN32)
   message(FATAL_ERROR "BCC64X runtime closure requires Windows PE")
endif()
if(NOT EXISTS "${ADECC_RUNTIME_EXECUTABLE}" OR
   NOT IS_DIRECTORY "${ADECC_RUNTIME_OUTPUT_DIR}")
   message(FATAL_ERROR "Executable or runtime output directory missing")
endif()
if(NOT ADECC_RUNTIME_CONFIGURATION MATCHES "^(Debug|Release)$")
   message(FATAL_ERROR "Unsupported runtime configuration: ${ADECC_RUNTIME_CONFIGURATION}")
endif()
# Script mode does not inherit the configured compiler/toolchain cache.
# Pin CMake's PE scanner to the selected Embarcadero LLVM tool, never PATH.
if(NOT DEFINED ADECC_RUNTIME_TOOLCHAIN_BIN OR
   NOT IS_DIRECTORY "${ADECC_RUNTIME_TOOLCHAIN_BIN}")
   message(FATAL_ERROR "Exact PE runtime closure requires the selected BCC64X bin64 directory")
endif()
set(_adecc_pe_objdump "${ADECC_RUNTIME_TOOLCHAIN_BIN}/llvm-objdump.exe")
if(NOT EXISTS "${_adecc_pe_objdump}" OR IS_DIRECTORY "${_adecc_pe_objdump}")
   message(FATAL_ERROR "Selected BCC64X PE scanner missing: ${_adecc_pe_objdump}; no PATH or external toolchain fallback")
endif()
set(CMAKE_GET_RUNTIME_DEPENDENCIES_PLATFORM "windows+pe")
set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL "objdump")
set(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND "${_adecc_pe_objdump}")

file(STRINGS "${ADECC_RUNTIME_ROOTS_FILE}" _roots ENCODING UTF-8)
set(_search)
foreach(_root IN LISTS _roots)
   if(NOT IS_DIRECTORY "${_root}")
      message(FATAL_ERROR "Missing active BuildEngine package: ${_root}")
   endif()
   foreach(_bin IN ITEMS
      "${_root}/bin/Win64x/${ADECC_RUNTIME_CONFIGURATION}"
      "${_root}/bin")
      if(IS_DIRECTORY "${_bin}")
         list(APPEND _search "${_bin}")
      endif()
   endforeach()
endforeach()
set(_seed)
if(DEFINED ADECC_RUNTIME_TOOLCHAIN_DLLS_FILE)
   file(STRINGS "${ADECC_RUNTIME_TOOLCHAIN_DLLS_FILE}" _names ENCODING UTF-8)
   foreach(_name IN LISTS _names)
      if(NOT _name MATCHES "^[A-Za-z0-9_+.-]+[.]dll$")
         message(FATAL_ERROR "Invalid runtime DLL name: ${_name}")
      endif()
      set(_file "${ADECC_RUNTIME_TOOLCHAIN_BIN}/${_name}")
      if(NOT EXISTS "${_file}")
         message(FATAL_ERROR "BCC64X runtime DLL missing: ${_file}")
      endif()
      list(APPEND _seed "${_file}")
   endforeach()
endif()
if(IS_DIRECTORY "${ADECC_RUNTIME_TOOLCHAIN_BIN}")
   list(APPEND _search "${ADECC_RUNTIME_TOOLCHAIN_BIN}")
endif()
list(REMOVE_DUPLICATES _search)

# Target output directories are isolated. Remove only DLLs previously staged
# by this target, before scanning, to prevent stale DLL version resolution.
set(_manifest "${ADECC_RUNTIME_OUTPUT_DIR}/.buildengine-runtime-closure.txt")
if(EXISTS "${_manifest}")
   file(STRINGS "${_manifest}" _previous ENCODING UTF-8)
   foreach(_name IN LISTS _previous)
      if(NOT _name MATCHES "^[A-Za-z0-9_+.-]+[.]dll$")
         message(FATAL_ERROR "Invalid previously staged DLL name: ${_name}")
      endif()
      file(REMOVE "${ADECC_RUNTIME_OUTPUT_DIR}/${_name}")
   endforeach()
endif()

# Resolve non-PE-imported runtime modules (e.g. Mesa Gallium WGL) only
# against declared managed package roots. The declared filename must be an
# unambiguous installed package artifact; no PATH or SDK lookup is permitted.
set(_dynamic_seed)
if(DEFINED ADECC_RUNTIME_DYNAMIC_DLLS_FILE AND
   EXISTS "${ADECC_RUNTIME_DYNAMIC_DLLS_FILE}")
   file(STRINGS "${ADECC_RUNTIME_DYNAMIC_DLLS_FILE}" _dynamic_names ENCODING UTF-8)
   list(REMOVE_DUPLICATES _dynamic_names)
   foreach(_name IN LISTS _dynamic_names)
      if(NOT _name MATCHES "^[A-Za-z0-9_+.-]+[.]dll$")
         message(FATAL_ERROR "Invalid declared dynamic DLL name: ${_name}")
      endif()
      # A previous staging pass or the former POST_BUILD copy must not cause
      # CMake's PE resolver to select an unmanaged local runtime copy.
      file(REMOVE "${ADECC_RUNTIME_OUTPUT_DIR}/${_name}")
      string(TOLOWER "${_name}" _wanted)
      set(_selected_dynamic "")
      foreach(_dir IN LISTS _search)
         # The explicitly declared BCC64X toolchain DLLs cannot substitute
         # for a managed package plugin.
         if(_dir STREQUAL "${ADECC_RUNTIME_TOOLCHAIN_BIN}")
            continue()
         endif()
         file(GLOB _candidates LIST_DIRECTORIES FALSE "${_dir}/*.dll")
         foreach(_candidate IN LISTS _candidates)
            get_filename_component(_basename "${_candidate}" NAME)
            string(TOLOWER "${_basename}" _lower)
            if(_lower STREQUAL _wanted)
               if(NOT _selected_dynamic STREQUAL "")
                  file(SHA256 "${_selected_dynamic}" _first_hash)
                  file(SHA256 "${_candidate}" _next_hash)
                  if(NOT _first_hash STREQUAL _next_hash)
                     message(FATAL_ERROR
                        "Ambiguous managed dynamic DLL ${_name}: "
                        "${_selected_dynamic} vs ${_candidate}")
                  endif()
               else()
                  set(_selected_dynamic "${_candidate}")
               endif()
            endif()
         endforeach()
      endforeach()
      if(_selected_dynamic STREQUAL "")
         message(FATAL_ERROR
            "Declared dynamic DLL ${_name} not found in managed package roots")
      endif()
      list(APPEND _dynamic_seed "${_selected_dynamic}")
   endforeach()
endif()
list(APPEND _seed ${_dynamic_seed})
list(REMOVE_DUPLICATES _seed)

# CMake's Windows PE resolver may leave an import unresolved even when a
# matching artifact exists in a declared package runtime directory. Resolve
# ONLY such imports by exact filename in those directories, then repeat the
# recursive PE scan with the artifact as an additional seed. No SDK fallback.
function(_adecc_find_managed_import name output)
   # PE imports are filenames, not search patterns. Probe each explicitly
   # declared runtime directory directly, preserving its provenance. CMake
   # globbing can be case-sensitive even on Windows, so do not glob *.dll.
   if(NOT name MATCHES "^[A-Za-z0-9_+.-]+[.]([Dd][Ll][Ll])$")
      message(FATAL_ERROR "Invalid PE import filename: ${name}")
   endif()
   set(_selected "")
   foreach(_dir IN LISTS _search)
      if(_dir STREQUAL "${ADECC_RUNTIME_TOOLCHAIN_BIN}")
         continue()
      endif()
      set(_candidate "${_dir}/${name}")
      if(NOT EXISTS "${_candidate}" OR IS_DIRECTORY "${_candidate}")
         continue()
      endif()
      if(NOT _selected STREQUAL "")
         file(SHA256 "${_selected}" _first_hash)
         file(SHA256 "${_candidate}" _next_hash)
         if(NOT _first_hash STREQUAL _next_hash)
            message(FATAL_ERROR
               "Conflicting managed PE import ${name}: "
               "${_selected} vs ${_candidate}")
         endif()
      else()
         set(_selected "${_candidate}")
      endif()
   endforeach()
   set(${output} "${_selected}" PARENT_SCOPE)
endfunction()

set(_resolved_all)
set(_round 0)
while(TRUE)
   math(EXPR _round "${_round} + 1")
   if(_round GREATER 64)
      message(FATAL_ERROR "Managed PE runtime closure did not converge")
   endif()
   file(GET_RUNTIME_DEPENDENCIES
      EXECUTABLES "${ADECC_RUNTIME_EXECUTABLE}"
      LIBRARIES ${_seed}
      DIRECTORIES ${_search}
      PRE_EXCLUDE_REGEXES "^(api-ms-win-|ext-ms-)"
      POST_EXCLUDE_REGEXES "[/\\\\][Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\]"
      RESOLVED_DEPENDENCIES_VAR _resolved
      UNRESOLVED_DEPENDENCIES_VAR _unresolved
      CONFLICTING_DEPENDENCIES_PREFIX _conflicts)
   if(_conflicts_FILENAMES)
      message(FATAL_ERROR "PE dependency collisions: ${_conflicts_FILENAMES}")
   endif()
   list(APPEND _resolved_all ${_resolved})
   list(REMOVE_DUPLICATES _resolved_all)
   set(_added FALSE)
   foreach(_missing IN LISTS _unresolved)
      string(TOLOWER "${_missing}" _lower)
      if(_lower MATCHES "^(api-ms-win-|ext-ms-)" OR
         EXISTS "$ENV{SystemRoot}/System32/${_missing}")
         continue()
      endif()
      _adecc_find_managed_import("${_missing}" _managed)
      if(NOT _managed STREQUAL "")
         list(FIND _seed "${_managed}" _seed_index)
         if(_seed_index EQUAL -1)
            list(APPEND _seed "${_managed}")
            set(_added TRUE)
            message(STATUS "[RUNTIME] Resolved managed PE import ${_missing}: ${_managed}")
         endif()
      endif()
   endforeach()
   if(NOT _added)
      break()
   endif()
endwhile()
set(_resolved ${_resolved_all})

# On failure, trace imports from the executable and explicitly declared
# runtime seeds through the resolved PE closure. Use the existing BCC64X
# llvm-objdump; never probe PATH, Visual Studio or an unrelated SDK.
function(_adecc_trace_pe_import missing output)
   set(_objdump "${ADECC_RUNTIME_TOOLCHAIN_BIN}/llvm-objdump.exe")
   if(NOT EXISTS "${_objdump}")
      set(${output} "Importer unavailable: BCC64X llvm-objdump.exe not found at ${_objdump}" PARENT_SCOPE)
      return()
   endif()

   set(_available "${ADECC_RUNTIME_EXECUTABLE}" ${_seed} ${_resolved})
   list(REMOVE_DUPLICATES _available)
   set(_queue "${ADECC_RUNTIME_EXECUTABLE}" ${_seed})
   set(_chains "${ADECC_RUNTIME_EXECUTABLE}" )
   # Track full chains by a stable key derived from each absolute path.
   foreach(_root IN LISTS _seed)
      string(MD5 _key "${_root}")
      set(_chain_${_key} "${_root} [declared runtime seed]")
   endforeach()
   string(MD5 _key "${ADECC_RUNTIME_EXECUTABLE}")
   set(_chain_${_key} "${ADECC_RUNTIME_EXECUTABLE}")
   set(_visited)
   string(TOLOWER "${missing}" _wanted)

   while(_queue)
      list(POP_FRONT _queue _module)
      list(FIND _visited "${_module}" _seen)
      if(NOT _seen EQUAL -1)
         continue()
      endif()
      list(APPEND _visited "${_module}")
      if(NOT EXISTS "${_module}")
         continue()
      endif()
      execute_process(COMMAND "${_objdump}" -p "${_module}"
         RESULT_VARIABLE _status OUTPUT_VARIABLE _imports
         ERROR_VARIABLE _diagnostic)
      if(NOT _status EQUAL 0)
         set(${output} "Could not inspect ${_module}: ${_diagnostic}" PARENT_SCOPE)
         return()
      endif()
      string(REGEX MATCHALL "DLL Name:[ \t]*[A-Za-z0-9_+.-]+[.]([Dd][Ll][Ll])" _matches "${_imports}")
      string(MD5 _parent_key "${_module}")
      foreach(_match IN LISTS _matches)
         string(REGEX REPLACE "^DLL Name:[ \t]*" "" _import "${_match}")
         string(TOLOWER "${_import}" _import_lower)
         if(_import_lower STREQUAL _wanted)
            set(${output}
               "Import chain: ${_chain_${_parent_key}} -> ${_import}\nImporting PE module: ${_module}"
               PARENT_SCOPE)
            return()
         endif()
         # Only traverse modules selected by the original PE dependency
         # resolver. The trace must not discover new SDK/package candidates.
         foreach(_candidate IN LISTS _available)
            get_filename_component(_candidate_name "${_candidate}" NAME)
            string(TOLOWER "${_candidate_name}" _candidate_lower)
            if(_candidate_lower STREQUAL _import_lower)
               string(MD5 _candidate_key "${_candidate}")
               if(NOT DEFINED _chain_${_candidate_key})
                  set(_chain_${_candidate_key}
                     "${_chain_${_parent_key}} -> ${_candidate}")
                  list(APPEND _queue "${_candidate}")
               endif()
               break()
            endif()
         endforeach()
      endforeach()
   endwhile()
   set(${output} "Importer not located among resolved PE modules and declared runtime seeds" PARENT_SCOPE)
endfunction()

foreach(_missing IN LISTS _unresolved)
   string(TOLOWER "${_missing}" _lower)
   if(_lower MATCHES "^(api-ms-win-|ext-ms-)" OR
      EXISTS "$ENV{SystemRoot}/System32/${_missing}")
      continue()
   endif()
   # A managed import can remain in CMake's unresolved list even after
   # its exact artifact was explicitly seeded. It is already part of the
   # recursively scanned and staged closure; do not report a false failure.
   _adecc_find_managed_import("${_missing}" _managed)
   if(NOT _managed STREQUAL "")
      list(FIND _seed "${_managed}" _managed_index)
      if(NOT _managed_index EQUAL -1)
         continue()
      endif()
   endif()
   _adecc_trace_pe_import("${_missing}" _import_diagnostic)
   message(FATAL_ERROR "Unresolved PE import: ${_missing}.\n"
      "${_import_diagnostic}\n"
      "Declare its active BuildEngine package instead of staging the entire SDK.")
endforeach()

set(_selected ${_resolved} ${_seed})
list(REMOVE_DUPLICATES _selected)
# A migrated VTK consumer must not silently stage VTK's former bundled
# versions of libraries supplied by the BuildEngine package catalog.
if(DEFINED ADECC_RUNTIME_FORBIDDEN_DLLS_FILE AND EXISTS "${ADECC_RUNTIME_FORBIDDEN_DLLS_FILE}")
   file(STRINGS "${ADECC_RUNTIME_FORBIDDEN_DLLS_FILE}" _forbidden ENCODING UTF-8)
   foreach(_source IN LISTS _selected)
      get_filename_component(_name "${_source}" NAME)
      string(TOLOWER "${_name}" _name_lower)
      foreach(_obsolete IN LISTS _forbidden)
         string(TOLOWER "${_obsolete}" _obsolete_lower)
         if(_name_lower STREQUAL _obsolete_lower)
            _adecc_trace_pe_import("${_name}" _import_diagnostic)
            message(FATAL_ERROR
               "VTK external dependency contract violated: ${_name} selected from ${_source}.\n"
               "${_import_diagnostic}\n"
               "Rebuild and publish the VTK producer with its managed external packages; "
               "do not remove or rename a DLL while it is still PE-imported.")
         endif()
      endforeach()
   endforeach()
endif()
set(_copied)
set(_keys)
set(_sources)
file(TO_CMAKE_PATH "$ENV{SystemRoot}" _sys)
string(TOLOWER "${_sys}" _sys)
foreach(_source IN LISTS _selected)
   get_filename_component(_name "${_source}" NAME)
   string(TOLOWER "${_name}" _key)
   if(NOT _key MATCHES "[.]dll$")
      continue()
   endif()
   file(TO_CMAKE_PATH "${_source}" _normalized)
   string(TOLOWER "${_normalized}" _normalized)
   string(FIND "${_normalized}" "${_sys}/" _syspos)
   if(NOT _sys STREQUAL "" AND _syspos EQUAL 0)
      continue()
   endif()

   # Do not package arbitrary copies from PATH or the flattened Win64x SDK.
   set(_approved FALSE)
   foreach(_dir IN LISTS _search)
      file(TO_CMAKE_PATH "${_dir}" _dir_norm)
      string(TOLOWER "${_dir_norm}" _dir_norm)
      string(REGEX REPLACE "/+$" "" _dir_norm "${_dir_norm}")
      string(FIND "${_normalized}" "${_dir_norm}/" _position)
      if(_position EQUAL 0)
         set(_approved TRUE)
         break()
      endif()
   endforeach()
   if(NOT _approved)
      message(FATAL_ERROR "Unmanaged PE import ${_source}; "
         "use a declared BuildEngine package runtime directory")
   endif()

   list(FIND _keys "${_key}" _existing)
   if(_existing GREATER_EQUAL 0)
      list(GET _sources ${_existing} _other)
      file(SHA256 "${_source}" _hash)
      file(SHA256 "${_other}" _other_hash)
      if(NOT _hash STREQUAL _other_hash)
         message(FATAL_ERROR "DLL basename collision: ${_source} vs ${_other}")
      endif()
      continue()
   endif()
   file(READ "${_source}" _mz OFFSET 0 LIMIT 2 HEX)
   if(NOT _mz STREQUAL "4d5a")
      message(FATAL_ERROR "Not a PE binary: ${_source}")
   endif()
   file(COPY_FILE "${_source}" "${ADECC_RUNTIME_OUTPUT_DIR}/${_name}"
      ONLY_IF_DIFFERENT)
   list(APPEND _keys "${_key}")
   list(APPEND _sources "${_source}")
   list(APPEND _copied "${_name}")
endforeach()
list(SORT _copied)
string(REPLACE ";" "\n" _text "${_copied}")
file(WRITE "${_manifest}" "${_text}\n")
list(LENGTH _copied _count)
message(STATUS "[RUNTIME] ${_count} DLLs (recursive PE imports) for ${ADECC_RUNTIME_EXECUTABLE}")
