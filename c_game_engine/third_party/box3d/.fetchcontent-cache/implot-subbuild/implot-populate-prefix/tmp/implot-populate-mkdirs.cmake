# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "K:/box3d/.fetchcontent-cache/implot-src")
  file(MAKE_DIRECTORY "K:/box3d/.fetchcontent-cache/implot-src")
endif()
file(MAKE_DIRECTORY
  "K:/box3d/.fetchcontent-cache/implot-build"
  "K:/box3d/.fetchcontent-cache/implot-subbuild/implot-populate-prefix"
  "K:/box3d/.fetchcontent-cache/implot-subbuild/implot-populate-prefix/tmp"
  "K:/box3d/.fetchcontent-cache/implot-subbuild/implot-populate-prefix/src/implot-populate-stamp"
  "K:/box3d/.fetchcontent-cache/implot-subbuild/implot-populate-prefix/src"
  "K:/box3d/.fetchcontent-cache/implot-subbuild/implot-populate-prefix/src/implot-populate-stamp"
)

set(configSubDirs Debug)
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "K:/box3d/.fetchcontent-cache/implot-subbuild/implot-populate-prefix/src/implot-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "K:/box3d/.fetchcontent-cache/implot-subbuild/implot-populate-prefix/src/implot-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
