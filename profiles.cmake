# Register compiled adapters here. Script discovery is independent of the build.
set(RETROPRISM_PROFILES "")
option(RETROPRISM_DOMINION "Build Dominion Wars graphics host" ON)
if(RETROPRISM_DOMINION)
  list(APPEND RETROPRISM_PROFILES dominion-wars)
endif()

option(RETROPRISM_LEGACY "Build experimental Star Trek Legacy graphics host" OFF)
if(RETROPRISM_LEGACY)
  list(APPEND RETROPRISM_PROFILES star-trek-legacy)
endif()
