# README 2018.4 version (deprecated)
# - the below commands related with cmake are tested in Windows 10 (with MinGW compiler)
# - cmake command might be different in Ubuntu and OSX

# Env - MinGW in Windows 10
# in project root
# >mkdir build
# >cd build
# >cmake ../src -G "MinGW Makefiles"
# >mingw32-make
# >salt.exe


CMAKE_MINIMUM_REQUIRED ( VERSION 3.14 )
project(salt)
SET ( CMAKE_CXX_COMPILER "g++" )
SET ( CMAKE_CXX_STANDARD 11)

if (APPLE)
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 ")
endif()
if (UNIX)
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 -pthread")
endif()

#SET ( CMAKE_BUILD_TYPE Debug )
SET ( CMAKE_BUILD_TYPE Release )

# release - statically linking boost
# set(Boost_USE_STATIC_LIBS ON)

if (APPLE)
    find_package(Boost COMPONENTS system filesystem serialization REQUIRED)
endif()
if (UNIX)
    find_package(Boost COMPONENTS system filesystem thread serialization REQUIRED)
endif()


if (Boost_FOUND)
    include_directories(${Boost_INCLUDE_DIRS})
    # link_directories({Boost_FILESYSTEM_LIBRARY})
    # link_directories(/usr/local/Cellar/boost/1.67.0_1/lib)
    message(STATUS "Boost_INCLUDE_DIRS: ${Boost_INCLUDE_DIRS}")
    message(STATUS "Boost_LIBRARY_DIRS: ${Boost_FILESYSTEM_LIBRARY}")
    #    message(STATUS "Boost_VERSION: ${Boost_VERSION}")
endif()

#find_library(SALTLIB NAMES libsalt-1.0.dylib HINTS ./lib/ REQUIRED)

#message(STATUS "SALT_LIB: ${SALTLIB}")

INCLUDE_DIRECTORIES(./ ../ ../include ../lib)

if (CMAKE_BUILD_TYPE MATCHES Debug)
    add_definitions(-DDEBUG=1)
endif()

# SET (CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BUILD_TYPE} )
# SET (CMAKE_RUNTIME_OUTPUT_DIRECTORY "../../" )
# SET (CMAKE_LIBRARY_OUTPUT_DIRECTORY "../../lib")
# SET (CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BUILD_TYPE}/lib )
# SET (CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/../bin)
if(NOT CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
#SET (CMAKE_LIBRARY_OUTPUT_DIRECTORY "../lib")
SET (PROJECT_ROOT_DIR ${CMAKE_SOURCE_DIR}/..)

#if(APPLE)
#    set(CMAKE_C_COMPILER clang)
#    set(CMAKE_CXX_COMPILER clang++)
#
#    if(CMAKE_C_COMPILER_ID MATCHES "Clang\$")
#        set(OpenMP_C_FLAGS "-Xpreprocessor -fopenmp")
#        set(OpenMP_C_LIB_NAMES "omp")
#        set(OpenMP_omp_LIBRARY omp)
##        set(OpenMP_C_INCLUDE_DIR "/usr/local/opt/libomp/include")
#    endif()
#
#    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang\$")
#        set(OpenMP_CXX_FLAGS "-Xpreprocessor -fopenmp")
#        set(OpenMP_CXX_LIB_NAMES "omp")
#        set(OpenMP_omp_LIBRARY omp)
##        set(OpenMP_CXX_INCLUDE_DIR "/usr/local/opt/libomp/include")
##        set(OpenMP_CXX_LIBRARIES "/usr/local/opt/libomp/lib")
#    endif()
#
#endif()

find_package(OpenMP REQUIRED COMPONENTS CXX)
#if (OpenMP_FOUND)
#    include_directories(${OpenMP_CXX_INCLUDE_DIRS})
#    link_directories(${OpenMP_CXX_LIBRARIES})
#    # link_directories({Boost_FILESYSTEM_LIBRARY})
#    # link_directories(/usr/local/Cellar/boost/1.67.0_1/lib)
#    message(STATUS "OpenMP_INCLUDE_DIRS: ${OpenMP_CXX_INCLUDE_DIRS}")
#    message(STATUS "OpenMP_LIBRARY_DIRS: ${OpenMP_CXX_LIBRARIES}")
#    #    message(STATUS "Boost_VERSION: ${Boost_VERSION}")
#endif()


# NOTE THAT ${CMAKE_SOURCE_DIR} is located in /~~/salt_project_root/src/

SET (SALT_SRC
        Object/Agent/Route.cpp
        Object/Agent/VehicleInterface.cpp
        Object/Agent/VehicleSimple.cpp
        Object/Agent/VehicleV4.cpp
        Object/Event/EventInterface.cpp
        Object/Network/CellInterface.cpp
        Object/Network/CellVersion4.cpp
        Object/Network/Connection.cpp
        Object/Network/Link.cpp
        Object/Network/Node.cpp
        Object/Output/OutputWriter.cpp
        Object/TrafficSignal/TrafficSignal.cpp
        Object/TrafficSignal/TrafficSignalSchedule.cpp
        Object/EventManager.cpp
        Object/NetworkManager.cpp
        Object/TrafficSignalManager.cpp
        Object/VehicleManager.cpp

        Router/Router.cpp
        Router/CalibrationRuntime.cpp
        Router/CalibrationBuilder.cpp
        Router/AnalyticalTrafficModel.cpp
        Router/Router_AnalyticalV0_Method.cpp

        Controller/ModelInterface.cpp
        Controller/SimulationController.cpp
        Controller/ModelV4.cpp

        utils/config.cpp
        utils/etc.cpp
        utils/ParserSALT.cpp
        utils/ParserSUMO.cpp

        SimScenarioInfo.cpp
        SaltConfigInfo.cpp

        ../include/Controller/ModelInterface.h
        ../include/Controller/ModelV4.h
        ../include/Controller/SimulationController.h
        ../include/Object/Agent/VehicleInterface.h
        ../include/Object/Agent/VehicleSimple.h
        ../include/Object/Agent/VehicleV4.h
        ../include/Object/Agent/Route.h
        ../include/Object/Event/EventInterface.h
        ../include/Object/Network/CellInterface.h
        ../include/Object/Network/CellVersion4.h
        ../include/Object/Network/Connection.h
        ../include/Object/Network/Link.h
        ../include/Object/Network/Node.h
        ../include/Object/Output/OutputWriter.h
        ../include/Object/TrafficSignal/TrafficSignal.h
        ../include/Object/TrafficSignal/TrafficSignalSchedule.h
        ../include/Object/EventManager.h
        ../include/Object/NetworkManager.h
        ../include/Object/TrafficSignalManager.h
        ../include/Object/VehicleManager.h
        ../include/Router/Router.h
        ../include/utils/config.h
        ../include/utils/etc.h
        ../include/utils/ParserInterface.h
        ../include/utils/ParserSUMO.h
        ../include/utils/ParserSALT.h
        ../include/SimScenarioInfo.h
        ../include/SaltConfigInfo.h

        ../lib/json/json.h
        ../lib/json/json-forwards.h
        ../lib/jsoncpp.cpp
        ../lib/tinystr.h
        ../lib/tinystr.cpp
        ../lib/tinyxml.h
        ../lib/tinyxml.cpp
        ../lib/tinyxmlerror.cpp
        ../lib/tinyxmlparser.cpp
        ../lib/CSVReader.h
        ../lib/CSVReader.cpp
        ../lib/CSVWriter.h
)

#SET (COMM_SRC
#        comm/CmdProcessServer.cpp
#        comm/CmdSender.cpp
#        comm/ConnectionServer.cpp
#        comm/MasterCommunicator.cpp
#        comm/MasterHandler.cpp
#        comm/SyncClient.cpp
#        comm/SyncServer.cpp
#        comm/WorkerCommunicator.cpp
#        comm/WorkerHandler.cpp
#        comm/WorkerManager.cpp
#        Controller/MasterGlobalSimController.cpp
#        Controller/WorkerLocalSimController.cpp
#
#        ../include/comm/CmdMessage.hpp
#        ../include/comm/CmdProcessServer.hpp
#        ../include/comm/CmdSender.hpp
#        ../include/comm/Connection.hpp
#        ../include/comm/ConnectionServer.hpp
#        ../include/comm/IGlobalSimController.hpp
#        ../include/comm/ILocalSimController.hpp
#        ../include/comm/MasterCommunicator.hpp
#        ../include/comm/MasterHandler.hpp
#        ../include/comm/SerializeTuple.hpp
#        ../include/comm/SyncClient.hpp
#        ../include/comm/SyncMessage.hpp
#        ../include/comm/SyncServer.hpp
#        ../include/comm/WorkerCommunicator.hpp
#        ../include/comm/WorkerHandler.hpp
#        ../include/comm/WorkerManager.hpp
#        ../include/Controller/MasterGlobalSimController.hpp
#        ../include/Controller/WorkerLocalSimController.hpp
#)

ADD_EXECUTABLE(
        salt-standalone

        SaltStandalone.cpp

        ${SALT_SRC}
)

ADD_EXECUTABLE(
        salt-standalone-duar

        SaltStandalone_DuaR.cpp

        ${SALT_SRC}
)

ADD_EXECUTABLE(
        salt-standalone-mpduar

        SaltStandalone_MPDuaR.cpp

        ${SALT_SRC}
)


ADD_EXECUTABLE(
        salt-standalone-event

        SaltStandalone_Event.cpp

        ${SALT_SRC}
)

ADD_EXECUTABLE(
        salt-standalone-mpduar-event

        SaltStandalone_MPDuaR_Event.cpp

        ${SALT_SRC}
)

#ADD_EXECUTABLE(
#        salt-router
#
#        SaltRouter.cpp
#
#        ${SALT_SRC}
#)
#
#ADD_EXECUTABLE(
#        salt-validator
#
#        SaltValidation.cpp
#
#        ${SALT_SRC}
#)

#ADD_EXECUTABLE(
#        salt-master
#
#        SaltMaster.cpp
#
#        ${COMM_SRC}
#        ${SALT_SRC}
#)

#TARGET_COMPILE_DEFINITIONS (salt-master PUBLIC -DDISTRIBUTED )
#
#ADD_EXECUTABLE(
#        salt-worker
#
#        SaltWorker.cpp
#
#        ${COMM_SRC}
#        ${SALT_SRC}
#)
#TARGET_COMPILE_DEFINITIONS (salt-worker PUBLIC -DDISTRIBUTED )

###########
# LIBSALT #
###########

if (${CMAKE_VERSION} VERSION_GREATER 3.13.0)
    # UseSWIG generates standard target names
    cmake_policy(SET CMP0078 NEW)
    cmake_policy(SET CMP0079 NEW)
endif()
if (${CMAKE_VERSION} VERSION_GREATER 3.14.0)
    # pass module name to swig compiler
    cmake_policy(SET CMP0086 NEW)
endif()

SET (libsalt_SRC
        libsalt/LibsaltDefs.h
        libsalt/Simulation.cpp
        libsalt/Simulation.h
        libsalt/Node.cpp
        libsalt/Node.h
        libsalt/Link.cpp
        libsalt/Link.h
        libsalt/Lane.cpp
        libsalt/Lane.h
        libsalt/Cell.cpp
        libsalt/Cell.h
        libsalt/Connection.cpp
        libsalt/Connection.h
        libsalt/TrafficSignal.cpp
        libsalt/TrafficSignal.h
        libsalt/Vehicle.cpp
        libsalt/Vehicle.h
        libsalt/VisMsg.h
        libsalt/VisClient.cpp
        libsalt/VisClient.hpp
        libsalt/Routing.cpp
        libsalt/Routing.h
        libsalt/Event.cpp
        libsalt/Event.h
)

#add_library(saltstatic STATIC ${SALT_SRC} ${libsalt_SRC})
add_library(saltstatic STATIC ${SALT_SRC})
set_property(TARGET saltstatic PROPERTY POSITION_INDEPENDENT_CODE ON)
set_property(TARGET saltstatic PROPERTY FOLDER "libsalt")
target_link_libraries(saltstatic PUBLIC OpenMP::OpenMP_CXX)

add_library(libsaltstatic STATIC ${libsalt_SRC})
set_property(TARGET libsaltstatic PROPERTY POSITION_INDEPENDENT_CODE ON)
set_property(TARGET libsaltstatic PROPERTY FOLDER "libsalt")

set(saltlibs saltstatic libsaltstatic ${Python3_LIBRARIES})

include_directories(./ ../ ../include ../include/Controller ../include/Object ../lib)

set(ENABLE_PYTHON_BINDINGS ON CACHE BOOL "Build Python Bindings")
set(DEFAULT_LIBSALT_PYTHON ON CACHE BOOL "Include Python Bindings in the ALL target")

find_package(SWIG 3.0)
if (SWIG_FOUND)
    set(ENABLED_FEATURES "${ENABLED_FEATURES} SWIG")
endif ()

#set(Python_ADDITIONAL_VERSIONS 3.7) # it may help in finding the correct python for libsumo
#find_package(PythonInterp REQUIRED)
#message(STATUS "Found Python: " ${PYTHON_EXECUTABLE})
find_package (Python3 COMPONENTS Interpreter Development)
include_directories(${Python3_INCLUDE_DIRS})
link_libraries(${Python3_LIBRARIES})
execute_process(COMMAND ${PYTHON_EXECUTABLE} -c "import setuptools" RESULT_VARIABLE SETUPTOOLS_MISSING)

if (SWIG_FOUND)
    include(${SWIG_USE_FILE})
    set_source_files_properties(libsalt/libsalt.i PROPERTIES CPLUSPLUS ON)
    file(GLOB LIBSALT_HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/libsalt/*.h")
    find_package(Python3)
    if (ENABLE_PYTHON_BINDINGS)
        if (MSVC)
            # recheck that the platform of the generator and python matches
            execute_process(COMMAND ${PYTHON_EXECUTABLE} -c "import sys; print(sys.maxsize > 2**32)"
                    OUTPUT_VARIABLE IS_PYTHON64 OUTPUT_STRIP_TRAILING_WHITESPACE)
            if (${CMAKE_MODULE_LINKER_FLAGS} STREQUAL "/machine:x64")
                if (${IS_PYTHON64} STREQUAL "False")
                    message(STATUS "Did not find Python 64 bit. Please set PYTHON_EXECUTABLE, PYTHON_INCLUDE_DIR and PYTHON_LIBRARY manually.")
                    set(PYTHONLIBS_FOUND OFF)
                endif()
            else()
                if (${IS_PYTHON64} STREQUAL "True")
                    message(STATUS "Did not find Python 32 bit. Please set PYTHON_EXECUTABLE, PYTHON_INCLUDE_DIR and PYTHON_LIBRARY manually.")
                    set(PYTHONLIBS_FOUND OFF)
                endif()
            endif()
        endif()

        if (Python3_LIBRARIES)
            if (PYTHON_DEBUG_LIBRARY OR NOT "${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
                include_directories(${PYTHON_INCLUDE_PATH})

                # set(CMAKE_SWIG_FLAGS "")
                set(CMAKE_SWIG_FLAGS "-keyword") # is necessary for using keyword args, but generates lots of warnings
                # other options which should be evaluated: -builtin, -modern, -extranative
                set(ABTS_LIBSALT_OUTPUT_DIR "${CMAKE_BINARY_DIR}/python" CACHE PATH "Isolated generated Python binding output")
                set(CMAKE_SWIG_OUTDIR ${ABTS_LIBSALT_OUTPUT_DIR})
                set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${ABTS_LIBSALT_OUTPUT_DIR})
                set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_DEBUG ${ABTS_LIBSALT_OUTPUT_DIR})
                set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE ${ABTS_LIBSALT_OUTPUT_DIR})
                set(SWIG_MODULE_libsalt_EXTRA_DEPS ${LIBSALT_HEADERS})

                if (${CMAKE_VERSION} VERSION_GREATER 3.8.0)
                    SWIG_ADD_LIBRARY(libsalt LANGUAGE python SOURCES libsalt/libsalt.i)
                else()
                    SWIG_ADD_MODULE(libsalt python libsalt/libsalt.i)
                endif()

                if (NOT DEFAULT_LIBSALT_PYTHON)
                    # needed to selectively build the python module on the build server
                    set_property(TARGET ${SWIG_MODULE_libsalt_REAL_NAME} PROPERTY EXCLUDE_FROM_ALL TRUE)
                endif()

                if (MSVC OR APPLE)
                    # disable python module for the debug build because virtually no one has a python debug dll to link against
                    set_property(TARGET ${SWIG_MODULE_libsalt_REAL_NAME} PROPERTY EXCLUDE_FROM_DEFAULT_BUILD_DEBUG TRUE)
                    set_property(TARGET ${SWIG_MODULE_libsalt_REAL_NAME} PROPERTY FOLDER "libsalt")
                    swig_link_libraries(libsalt saltstatic libsaltstatic ${Python3_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT} OpenMP::OpenMP_CXX)
                else()
                    swig_link_libraries(libsalt -Wl,--whole-archive saltstatic libsaltstatic  -Wl,--no-whole-archive ${Python3_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT} OpenMP::OpenMP_CXX)
                endif()

                if (NOT ${SETUPTOOLS_MISSING})
                    install(
                            CODE "execute_process(COMMAND ${PYTHON_EXECUTABLE} ${PROJECT_ROOT_DIR}/tools/build/setup-libsalt.py clean --all install --root=\$ENV{DESTDIR}/ --prefix=${CMAKE_INSTALL_PREFIX} --optimize=1)"
                            COMPONENT pylibsalt)
                endif()
            endif()
        else()
            message(WARNING "ENABLE_PYTHON_BINDINGS is set but Python libraries were not found.")
        endif()
    endif()

endif()

#if(OpenMP_CXX_FOUND)
#    target_compile_options(salt-duarouter PUBLIC ${OpenMP_CXX_FLAGS})
#else()
#    message(FATAL_ERROR "OpenMP not found!")
#endif()

if (Boost_FOUND)
    target_link_libraries(salt-standalone ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
    target_link_libraries(salt-standalone-duar ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
    target_link_libraries(salt-standalone-mpduar ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
    target_link_libraries(salt-standalone-event ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
    target_link_libraries(salt-standalone-mpduar-event ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
#        target_link_libraries(salt-standalone ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
#        target_link_libraries(salt-duarouter ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
#        target_link_libraries(salt-router ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
#        target_link_libraries(salt-validator ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
        
#        target_link_libraries(salt-duarouter ${OpenMP_CXX_LIBRARIES} ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})

#        target_link_libraries(salt-master ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
#        target_link_libraries(salt-worker ${Boost_FILESYSTEM_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY} ${Boost_SERIALIZATION_LIBRARY} ${CMAKE_THREAD_LIBS_INIT})
endif()

