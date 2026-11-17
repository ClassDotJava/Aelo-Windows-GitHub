# Orbit's All tools page exposes the native command registry. Check that
# every shipped Classic toolbar entry has a registry route or an explicit alias.
set(orbit_settings "${CMAKE_CURRENT_LIST_DIR}/app_settings")
file(READ "${orbit_settings}/commands.xml" orbit_registry)
file(GLOB orbit_toolbars "${orbit_settings}/toolbars*.xml")
if(NOT CMAKE_SCRIPT_MODE_FILE)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${orbit_settings}/commands.xml" ${orbit_toolbars})
endif()
foreach(orbit_toolbar IN LISTS orbit_toolbars)
  file(READ "${orbit_toolbar}" orbit_toolbar_xml)
  string(REGEX MATCHALL "<command[ \t\r\n]+[^>]*>" orbit_entries "${orbit_toolbar_xml}")
  foreach(orbit_entry IN LISTS orbit_entries)
    if(NOT orbit_entry MATCHES "name=\"([A-Za-z0-9_]+)\"")
      message(FATAL_ERROR "Malformed toolbar command in ${orbit_toolbar}: ${orbit_entry}")
    endif()
    set(orbit_id "${CMAKE_MATCH_1}")
    if(NOT orbit_id STREQUAL "voice" AND
       NOT orbit_registry MATCHES "<command[ \t\r\n]+[^>]*name=\"${orbit_id}\"")
      message(FATAL_ERROR "Classic toolbar command '${orbit_id}' has no Orbit action in ${orbit_toolbar}")
    endif()
  endforeach()
endforeach()
