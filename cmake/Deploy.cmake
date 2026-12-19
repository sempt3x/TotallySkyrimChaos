# Runs after every build (cmake -P). Builds the mod folder layout MO2 expects:
#   <mod>/SKSE/Plugins/TotallySkyrimChaos.dll
#   <mod>/SKSE/Plugins/TotallySkyrimChaos.pdb
#   <mod>/SKSE/Plugins/TotallySkyrimChaos.ini   (only copied if missing, so your edits survive)
#   <mod>/SKSE/Plugins/TotallySkyrimChaos/      (OBS.html, the HUD font, LICENSE.txt and THIRD-PARTY-NOTICES.md;
#                                                 with the config tool also DOTNET-LICENSE.txt and
#                                                 DOTNET-THIRD-PARTY-NOTICES.txt for the .NET runtime inside the .exe)
#   <mod>/TotallySkyrimChaos-Konfig.exe          (config tool, if it was built)

function(deploy_to target_dir overwrite_ini)
	set(plugins "${target_dir}/SKSE/Plugins")
	file(MAKE_DIRECTORY "${plugins}")
	file(COPY "${DLL}" DESTINATION "${plugins}")
	if(EXISTS "${PDB}")
		file(COPY "${PDB}" DESTINATION "${plugins}")
	endif()
	if(overwrite_ini OR NOT EXISTS "${plugins}/TotallySkyrimChaos.ini")
		file(COPY "${DATA_DIR}/SKSE/Plugins/TotallySkyrimChaos.ini" DESTINATION "${plugins}")
	endif()
	file(COPY "${DATA_DIR}/SKSE/Plugins/TotallySkyrimChaos" DESTINATION "${plugins}"
		PATTERN "OBS-state.json*" EXCLUDE)
	# the mod's own license and the notices the bundled libraries require with every copy of the DLL
	file(COPY_FILE "${SOURCE_DIR}/LICENSE" "${plugins}/TotallySkyrimChaos/LICENSE.txt")
	file(COPY_FILE "${SOURCE_DIR}/THIRD-PARTY-NOTICES.md" "${plugins}/TotallySkyrimChaos/THIRD-PARTY-NOTICES.md")
	if(TOOL AND EXISTS "${TOOL}")
		file(COPY "${TOOL}" DESTINATION "${target_dir}")
		# the .exe bundles the .NET runtime and WPF: their notices (copied by ConfigTool.csproj after publish)
		get_filename_component(tool_dir "${TOOL}" DIRECTORY)
		foreach(notice DOTNET-LICENSE.txt DOTNET-THIRD-PARTY-NOTICES.txt)
			if(EXISTS "${tool_dir}/${notice}")
				file(COPY "${tool_dir}/${notice}" DESTINATION "${plugins}/TotallySkyrimChaos")
			else()
				message(WARNING "${notice} missing next to the config tool")
			endif()
		endforeach()
	endif()
endfunction()

# build/mod always gets a fresh copy (it is the template for the zip): emptied first, so files from
# older builds (e.g. renamed ones) never end up in the zip
file(REMOVE_RECURSE "${MOD_DIR}")
deploy_to("${MOD_DIR}" TRUE)

file(MAKE_DIRECTORY "${DIST_DIR}")
set(zip "${DIST_DIR}/TotallySkyrimChaos-${VERSION}.zip")
file(REMOVE "${zip}")
set(zip_items SKSE)
if(TOOL AND EXISTS "${TOOL}")
	get_filename_component(tool_name "${TOOL}" NAME)
	list(APPEND zip_items "${tool_name}")
else()
	message(WARNING "Config tool not built (${TOOL}), the zip contains only the plugin")
endif()
execute_process(
	COMMAND "${CMAKE_COMMAND}" -E tar cf "${zip}" --format=zip ${zip_items}
	WORKING_DIRECTORY "${MOD_DIR}"
	RESULT_VARIABLE zip_result
)
if(NOT zip_result EQUAL 0)
	message(WARNING "Could not create ${zip}")
else()
	message(STATUS "Packaged ${zip}")
endif()

if(DEPLOY_DIR)
	deploy_to("${DEPLOY_DIR}" FALSE)
	message(STATUS "Deployed to ${DEPLOY_DIR}")
endif()
