# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial

# Find a static library and all of the static libraries that it uses.
# Parameters:
#   target  The library.
#   result  The name of the variable that receives the targets. It also holds those that are already found.
function(solidvnc_static_libraries target result)
  set(found ${${result}})
  get_target_property(original ${target} ALIASED_TARGET)
  if(original)
    set(target ${original})
  endif()
  get_target_property(type ${target} TYPE)
  if(NOT target IN_LIST found AND type STREQUAL "STATIC_LIBRARY")
    list(APPEND found ${target})
    foreach(property LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
      get_target_property(links ${target} ${property})
      # CMake writes a private library of a static library as $<LINK_ONLY:name>.
      string(REGEX REPLACE "\\$<LINK_ONLY:([^>]*)>" "\\1" links "${links}")
      foreach(link IN LISTS links)
        if(TARGET "${link}")
          solidvnc_static_libraries(${link} found)
        endif()
      endforeach()
    endforeach()
  endif()
  set(${result} ${found} PARENT_SCOPE)
endfunction()
