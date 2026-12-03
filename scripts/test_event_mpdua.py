import argparse
import math
import os
import json
import re
import libsalt
import logging
import psutil

cwd_path = os.getcwd()
this_file_dir_path = os.path.dirname(os.path.realpath(__file__))
salt_core_root_dir = os.path.join(this_file_dir_path, "../..")

default_conf_path = os.path.join(salt_core_root_dir, "conf", "salt.conf.json")
default_scenario_path = os.path.join(salt_core_root_dir, "data", "scenario.default.json")

def parse_args():
    parser = argparse.ArgumentParser(description="Run Dynamic Simulation")
    parser.add_argument('-c', '--conf', nargs='?', default=default_conf_path)
    parser.add_argument('-s', '--scenario', nargs='?', default=default_scenario_path)

    return parser.parse_args()

def getJsonObj(_jsonPath):
    f = open(_jsonPath, "r")
    #return json.load(f)
    data = re.sub("//.*", "", f.read(), re.MULTILINE)
    return json.loads(re.sub("//.*", "", data, re.MULTILINE))

def __get_logger():
    __logger = logging.getLogger('test_logger')
    formatter = logging.Formatter('%(asctime)s:%(module)s:%(levelname)s:%(message)s', '%Y-%m-%d %H:%M:%S')
    stream_handeler = logging.StreamHandler()
    stream_handeler.setFormatter(formatter)
    __logger.addHandler(stream_handeler)
    __logger.setLevel(logging.DEBUG) # if you want to see logs, change logging.WARNING to logging.DEBUG

    return __logger


def printVWT(link_id, period_list):
    print("libsalt.getCurrentStep()= {}".format(libsalt.getCurrentStep()))
    for i in range(len(period_list)):
        curStep = period_list[i][0]
        switchingTime = period_list[i][1]
        print( "libsalt.link.getAverageVehicleWaitingTime({}, {}, {}) = {}".format(link_id, curStep, switchingTime, libsalt.link.getAverageVehicleWaitingTime(link_id, curStep, switchingTime)))

def increaseStep(inc):
    for i in range(inc):
        libsalt.simulationStep()


def main():
    args = parse_args()

    confPath = os.path.join(cwd_path, args.conf)
    scenarioPath = os.path.join(cwd_path, args.scenario)

    print('args', args)
    print('conf path', confPath)
    print('scenario path', scenarioPath)

    scenarioJson = getJsonObj(scenarioPath)

    beginStep = scenarioJson['scenario']['time']['begin']
    endStep = scenarioJson['scenario']['time']['end']

    loaded = False
    rt = None

    try:
        # 1. Start simulation with Event + Router enabled
        libsalt.start(scenarioPath, '', 1, 1)
        loaded = True

        libsalt.setCurrentStep(beginStep)

        # 2. Initialize MPDUA Router
        rt = libsalt.routing()

        rt.preprocess_for_router()
        rt.build_init_routing_table()
        rt.gen_od_to_trip()
        rt.allocate_init_routes(0)

        # 3. Read routing configuration
        duaPeriod = rt.get_dua_sec_period()
        routerBegin = rt.get_router_time_begin()
        routerEnd = rt.get_router_time_end()

        if duaPeriod <= 0:
            raise ValueError(
                "Invalid dua_sec_period: {}".format(duaPeriod)
            )

        step = libsalt.getCurrentStep()

        # 4. Simulation loop
        while step <= endStep:

            # Calculate periodic routing condition
            # before executing the simulation step.
            periodicDue = (
                step % duaPeriod == 0
                and step > routerBegin
                and step < routerEnd
            )

            executedStep = step

            # -------------------------------------------------
            # STEP 1: Execute simulation
            #
            # Event START / END is processed within
            # libsalt.simulationStep().
            # -------------------------------------------------
            libsalt.simulationStep()

            # -------------------------------------------------
            # STEP 2: Check Event-Routing dirty state
            # -------------------------------------------------
            eventDirty = rt.has_event_routing_update()

            # -------------------------------------------------
            # STEP 3: Rebuild Routing Table
            #
            # Rebuild once if either:
            #   - periodic routing is due, or
            #   - Event changed the effective link state.
            # -------------------------------------------------
            if periodicDue or eventDirty:

                print(
                    "[EventRouting] rebuild time={} "
                    "periodic={} eventDirty={}".format(
                        executedStep,
                        int(periodicDue),
                        int(eventDirty)
                    ),
                    flush=True
                )

                rt.rebuild_routing_table()

                # ACK only after successful table rebuild.
                if eventDirty:
                    rt.acknowledge_event_routing_update()

                    if rt.has_event_routing_update():
                        raise RuntimeError(
                            "Event Routing Dirty ACK failed "
                            "at step {}".format(executedStep)
                        )

            # -------------------------------------------------
            # STEP 4: Periodic vehicle route reallocation
            #
            # Event-only updates rebuild the routing table,
            # but do not reallocate all vehicle routes.
            # -------------------------------------------------
            if periodicDue:

                print(
                    "[EventRouting] allocation time={} "
                    "periodic=1".format(executedStep),
                    flush=True
                )

                rt.allocate_inter_routes(executedStep, False)

            # -------------------------------------------------
            # STEP 5: Advance step
            # -------------------------------------------------
            step = libsalt.getCurrentStep()

            # Memory monitoring
            if step % 300 == 0:
                p = psutil.Process()
                rss = p.memory_info().rss / 2 ** 20

                print(
                    "Memory usage: {} MB".format(rss),
                    flush=True
                )

        # 5. Write completed route XML
        rt.write_file_route_xml_completed()

        print(
            "Python: Simulation with MPDUA Router End!!!",
            flush=True
        )

    finally:
        # Always release simulation resources.
        if loaded:
            libsalt.close()

    # 6. Final memory report
    p = psutil.Process()
    rss = p.memory_info().rss / 2 ** 20

    print(
        "Memory usage: {} MB".format(rss),
        flush=True
    )


if __name__ == '__main__':
    main()

