# Shared standalone AI configuration.
set(AI_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/AIModels.xml" CACHE FILEPATH "Central AI configuration")
function(ai_install_config theTarget)
   add_custom_target(${theTarget}_config ALL
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${AI_CONFIG_FILE}" "$<TARGET_FILE_DIR:${theTarget}>/AIModels.xml"
      DEPENDS "${AI_CONFIG_FILE}" VERBATIM)
   add_dependencies(${theTarget}_config ${theTarget})
   install(FILES "${AI_CONFIG_FILE}" DESTINATION . RENAME AIModels.xml)
endfunction()
