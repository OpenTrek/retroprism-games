# Register compiled adapters here. Script discovery is independent of the build.
set(RETROPRISM_PROFILES "")
option(RETROPRISM_DOMINION "Build Dominion Wars graphics host" ON)
if(RETROPRISM_DOMINION)
  list(APPEND RETROPRISM_PROFILES dominion-wars)
endif()
