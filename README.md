# AIxSIM Agent_Based_SIM

**Agent-Based Traffic Simulation (ABTS) for Exceptional Traffic Scenarios**

AIxSIM ABTS는 셀(Cell) 기반 차량 에이전트 모델을 이용하여 도시 도로망에서 개별 차량의 이동과 교통 흐름을 모사하는 교통 시뮬레이션 기술이다. 일반 교통상황뿐 아니라 재난, 도로 통제, 교통망 변화 등 예외상황(Exceptional Scenarios)에 따른 차량 이동 및 교통상태 변화를 분석하고, AI 학습 및 검증에 필요한 합성 교통데이터를 생성하는 데 활용할 수 있다.

본 저장소는 AIxSIM ABTS의 C++ 코어 정적 라이브러리(`libsaltstatic.a`), 헤더 파일, SWIG 기반 Python API(`libsalt`) 구현 및 시뮬레이션 실행 예제를 제공한다.

## 1. 주요 기술 및 기능

| 기술 | 설명 |
|---|---|
| 에이전트 기반 교통 시뮬레이션 | 차량별 경로, 이동 상태 및 도로 구간별 교통 흐름을 모사하는 Cell 기반 메조스코픽(Mesoscopic) 시뮬레이션 |
| 이벤트 기반 동적 교통망 | 도로 진입 제한, 임시 Connection 추가 및 복원 등 예외상황에 따른 교통망 변화 처리 |
| 동적 라우팅 | Multi-Path Dynamic User Assignment(MPDUA) 기반 교통상태 및 네트워크 변화 대응 경로 계산·할당 |
| 차량 출발시간 제어 | 출발 대기(Standby) 차량의 출발 예정 시각 변경 인터페이스 |
| 경유지 기반 라우팅 | 지정한 Link들을 순서대로 경유하는 경로 조회 인터페이스 |
| 교통신호 및 교통상태 연동 | 도로·차로·Cell·교차로·신호 상태 조회 및 외부 응용 연동 |
| 합성 교통데이터 생성 | 도로 단위 집계 통계 및 개별 차량의 링크 기반 이동 이력 생성 |
| 교통상태 및 차량 통계 계측 | 선택적 Link 유입·유출, 체류량, Queue 상태, 미도착 차량 및 차량 모집단 보존 진단 |
| 외부 응용 연동 | C++ Core와 SWIG/Python API를 통한 시뮬레이션 제어 및 데이터 접근 |

> 위 표는 ABTS 기술의 기능 범위를 설명한다. 출발시간 변경, 경유지 경로 조회, 이벤트 라우팅 갱신 API는 현재 공개 Wrapper에서 확인된다. 배포된 정적 라이브러리와 헤더·Wrapper의 정확한 버전 일치 및 실행 가능 여부는 배포 환경에서 별도 확인이 필요하다.

## 2. 시스템 아키텍처

```mermaid
flowchart TD
    I[도로망 / 교통수요 / 교통신호 / 이벤트 시나리오] --> S[Simulation Controller]
    S --> E[Event Manager]
    S --> N[Network Manager]
    S --> V[Vehicle Manager]
    S --> R[MPDUA Router]
    E --> N
    N --> R
    R --> V
    N --> C[Link / Lane / Cell / Connection]
    V <--> C
    T[Traffic Signal Manager] --> C
    C --> O[교통통계 / 차량 Trajectory]
    V --> O
    P[Python Application] <--> W[libsalt / SWIG]
    W <--> S
```

### 2.1 Cell 기반 차량 에이전트 모델

도로망을 Node, Link, Lane 및 Connection으로 표현하고, Link를 논리적 Cell로 분할하여 차량 에이전트의 이동을 처리한다. 차량의 출발 대기, 주행, 이동 대기 및 다음 Cell 수신 과정을 관리하여 차량별 이동과 네트워크 수준 교통상태를 함께 표현한다.

### 2.2 이벤트 기반 동적 시뮬레이션

이벤트의 시작 및 종료에 따라 도로 이용 상태와 연결 구조를 변경하는 방식이다. 내부 개발에서는 lane-level Connection 소유권 관리, 중첩 이벤트 처리, 연결 복원, 제한 도로 진입 대기 및 이벤트 기반 라우팅 갱신을 개발하였다.

### 2.3 동적 경로 탐색 및 차량 제어

교통상태에 따라 경로를 재계산·할당하는 MPDUA 라우팅과 경유지 기반 경로 조회, 출발 대기 차량의 출발시각 제어 기능을 연계하여 다양한 교통 운영 및 예외상황 시나리오를 구성할 수 있다.

### 2.4 외부 응용 프로그램 연동

C++ 코어 기능을 SWIG 기반 Python API로 노출하여 외부 프로그램에서 시뮬레이션 초기화, 시간 진행, 교통상태 조회, 차량 및 라우팅 관련 기능을 호출할 수 있도록 구성한다. 이를 활용하여 교통 운영 정책 분석, AI 기반 교통 제어 및 합성데이터 생성 워크플로를 구성할 수 있다.

## 3. 저장소 구조

```text
Agent_Based_SIM/
├── include/                 # C++ Core 헤더
│   ├── Controller/
│   ├── Object/
│   ├── Router/
│   └── utils/
├── lib/                     # 정적 라이브러리 및 의존 라이브러리
│   └── libsaltstatic.a
├── src/
│   ├── CMakeLists.txt       # CMake 빌드 구성
│   └── libsalt/             # C++ Wrapper 및 SWIG 인터페이스
├── scripts/
│   ├── default.py           # Python 시뮬레이션 예제
│   └── default.sh           # 실행 스크립트 예제
├── data/
│   └── SALT_202009_00940/   # 예제 도로망 및 차량 경로 데이터
├── c.sh                     # 빌드 스크립트
└── LICENSE
```

## 4. 빌드 및 실행 환경

### 4.1 의존성

| 항목 | 요구사항 / 참고사항 |
|---|---|
| C++ Compiler | g++, C++11 및 OpenMP 지원 |
| CMake | 3.14 이상 (현행 CMake 설정) |
| Boost | system, filesystem, thread, serialization; 기존 배포 환경은 1.74 |
| OpenMP | 현행 CMake에서 CXX 컴포넌트 필수 |
| SWIG | 3.0 이상 |
| Python | Python 3 Interpreter 및 Development; 기존 배포 환경은 3.8 |
| Python tools | setuptools |

기존 정적 라이브러리 빌드 환경으로 Ubuntu 20.04.3 LTS, Boost 1.74 및 Python 3.8이 기록되어 있다. 현재 배포 바이너리의 실제 빌드 환경 및 ABI 호환성은 별도로 확인해야 한다. CUDA는 기존 환경에 설치되어 있었으나 현행 CMake에서 필수 의존성으로 지정되어 있지는 않다.

Ubuntu 계열 환경의 의존성 설치 예시:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake swig \
    libboost-system-dev libboost-filesystem-dev \
    libboost-thread-dev libboost-serialization-dev \
    libgomp1 python3 python3-dev python3-setuptools
```

### 4.2 배포 구성과 빌드 시 유의사항

```bash
git clone https://github.com/AIxSIM/Agent_Based_SIM.git
cd Agent_Based_SIM
```

현재 공개 저장소는 전체 C++ Core 소스가 아닌 정적 라이브러리 중심의 배포 구성이다. 반면 `src/CMakeLists.txt`는 `src/Object/`, `src/Router/`, `src/Controller/` 등의 전체 Core 소스와 standalone 실행 타깃을 참조한다.

따라서 현재 공개 파일만으로 기존 CMake 설정을 그대로 실행하는 것은 보장되지 않는다. Python 바인딩을 재빌드하려면 배포 정적 라이브러리를 사용하는 별도 CMake 구성(Imported Static Library 등) 또는 해당 버전의 전체 Core 소스가 필요하다. 정적 라이브러리의 플랫폼·아키텍처, C++ ABI, Boost 및 Python 바인딩 환경도 확인해야 한다.

전체 Core 소스가 갖추어진 호환 환경에서의 기존 빌드 명령은 다음과 같다.

```bash
cmake -S src -B build
cmake --build build --target libsalt -j 8
```

기존 `c.sh`도 전체 소스 구성을 전제로 한다. 현재 CMake의 Python 바인딩 출력 기본 경로는 `build/python/`이다.

```bash
export PYTHONPATH="$PWD/build/python${PYTHONPATH:+:$PYTHONPATH}"
python3 -c 'import libsalt; print(libsalt.isLibsalt())'
```

위 명령은 호환되는 빌드가 완료된 후의 확인 절차이며, 현재 공개 저장소만을 사용한 신규 빌드 검증 결과를 의미하지 않는다.

## 5. 시뮬레이션 입력 및 실행

### 5.1 입력 데이터

`data/SALT_202009_00940/`에는 다음 예제 파일이 포함된다.

| 파일 | 설명 |
|---|---|
| `SALT_202009_00940.json` | 시뮬레이션 시나리오 설정 |
| `node.xml` | 도로망 Node 정보 |
| `edge.xml` | 도로망 Link 정보 |
| `connection.xml` | Link 및 Lane 간 연결 정보 |
| `tss.xml` | 교통신호 정보 |
| `dj_sample_mon.rou.xml` | 차량 경로 및 출발 정보 |

예제 시나리오 실행 전 출력 디렉터리, 시각화 서버 설정, 입력 경로 및 실행 환경을 확인한다. 기존 예제에는 특정 환경의 절대 출력 경로가 포함되어 있다.

### 5.2 Python 실행 예시

호환되는 `libsalt` 모듈을 설치하거나 빌드한 후 다음과 같이 시뮬레이션을 제어할 수 있다.

```python
import libsalt

scenario = "data/SALT_202009_00940/SALT_202009_00940.json"
libsalt.start(scenario)
try:
    while libsalt.getCurrentStep() <= libsalt.getEndStep():
        libsalt.simulationStep()
finally:
    libsalt.close()
```

위 코드는 일반 시뮬레이션의 API 호출 구조를 보여주는 예시이다. `scripts/default.py` 및 `scripts/default.sh`도 참고할 수 있으나, 기존 스크립트의 절대 경로, 시나리오 파일명 및 고정 종료 시각은 실행 환경에 맞게 수정해야 한다.

### 5.3 이벤트 시뮬레이션 및 라우터 실행 모드

`libsalt.start()`의 `options`와 `with_router` 인자를 설정하여 이벤트 시뮬레이션과 라우터 기능의 사용 여부를 선택할 수 있다.

```python
libsalt.start(args, outdirprefix="", options=0, with_router=0)
```

| 인자 | 값 | 의미 |
|---|---|---|
| `args` | 시나리오 JSON 경로 | 시뮬레이션 입력 설정 |
| `outdirprefix` | `""` (기본값) | 출력 이름 사용자 지정 인자; 아래 실행 모드 예시는 기본값 사용 |
| `options` | `0` / `1` | 일반 시뮬레이션 / 이벤트 시뮬레이션 |
| `with_router` | `0` / `1` | 라우터 미사용 / 라우터 사용 |

| 실행 모드 | `options` | `with_router` |
|---|---:|---:|
| 일반 시뮬레이션 | 0 | 0 |
| 일반 시뮬레이션 + 라우터 | 0 | 1 |
| 이벤트 시뮬레이션 | 1 | 0 |
| 이벤트 시뮬레이션 + 라우터 | 1 | 1 |

```python
# 네 가지 초기화 방식 중 하나를 선택한다.
libsalt.start(scenario, options=0, with_router=0)
# libsalt.start(scenario, options=0, with_router=1)
# libsalt.start(scenario, options=1, with_router=0)
# libsalt.start(scenario, options=1, with_router=1)
```

이벤트 실행에는 이벤트 입력이 포함된 호환 시나리오가 필요하며, 라우터 사용에는 해당 라우터의 입력 및 설정이 필요하다. `with_router=1`은 라우터 사용을 위한 초기화 선택이며, MPDUA 초기 경로 할당 및 주기적 재할당, 이벤트 기반 Routing Table rebuild/acknowledge 등은 해당 실행 드라이버의 라우팅 처리 절차에 따라 수행해야 한다. 일반 실행 예제인 `scripts/default.py`는 이러한 라우팅 루프를 제공하지 않는다.

현재 공개 `Simulation.cpp`에서는 `outdirprefix`가 비어 있지 않으면 별도 초기화 경로(`_load_with_outdir_prefix(options)`)를 사용하며 `with_router`를 전달하지 않는다. 따라서 위 조합은 `outdirprefix=""`를 기준으로 설명한다. 각 실행 모드의 바이너리 호환성과 실제 실행은 별도 확인이 필요하다. 한 세션을 종료(`libsalt.close()`)한 후 다른 모드로 초기화한다.

## 6. 주요 Python API

| API | 기능 |
|---|---|
| `libsalt.start(args, outdirprefix="", options=0, with_router=0)` | 시뮬레이션 초기화 및 이벤트·라우터 사용 모드 선택 (5.3절) |
| `libsalt.simulationStep(step=0)` | 시뮬레이션 진행 |
| `libsalt.getCurrentStep()` | 현재 시뮬레이션 시각 조회 |
| `libsalt.getBeginStep()` / `getEndStep()` | 시나리오 시작·종료 시각 조회 |
| `libsalt.close()` | 시뮬레이션 종료 |
| `libsalt.vehicle.getStandbyVehicles()` | 출발 대기 차량 조회 |
| `libsalt.vehicle.getRunningVehicles()` | 주행 차량 조회 |
| `libsalt.vehicle.setDepartureTime(vehicleID, departureTime)` | 출발 대기 차량의 출발시각 변경 |
| `libsalt.routing().get_routing_path(from_link, to_link)` | 두 Link 사이의 경로 조회 |
| `libsalt.routing().get_routing_path_via(from_link, to_link, via_links)` | 순서가 지정된 경유 Link 기반 경로 조회 |
| `libsalt.routing().has_event_routing_update()` | 이벤트 기반 라우팅 갱신 요청 조회 |
| `libsalt.routing().rebuild_routing_table()` | 라우팅 테이블 재구축 |
| `libsalt.routing().acknowledge_event_routing_update()` | 이벤트 갱신 요청 처리 완료 표시 |
| `libsalt.event().getPlannedEvents(curstep)` | 예정 이벤트 조회 |
| `libsalt.link.getTrafficStats(linkID)` | 지정 Link의 직전 완료 통계 구간 조회 (지원 빌드 필요) |
| `libsalt.link.getAllTrafficStats()` | 전체 Link의 직전 완료 통계 구간 조회 (지원 빌드 필요) |

API 목록은 현재 공개 `src/libsalt/` 헤더 및 SWIG 인터페이스를 기준으로 작성하였다. 차량·라우팅 API는 해당 시뮬레이션 상태 및 초기화 조건을 충족해야 한다. 경유지 기반 경로 조회는 기존 라우팅 테이블이 준비된 상태에서 사용하며, 그 자체로 라우팅 테이블을 재구축하거나 차량 경로를 할당하지 않는다.

## 7. 합성 교통데이터 생성 및 활용

AIxSIM ABTS는 일반 및 예외 교통상황에서 도로 단위 교통상태와 차량별 이동 정보를 생성하는 데 활용된다. 기존 출력과 선택적 교통상태·차량 진단 출력을 함께 활용할 수 있다.

### 7.1 기본 출력 데이터

| 데이터 유형 | 설명 |
|---|---|
| `PeriodicOutput.csv` | 일정 시간 구간별 Link 단위 교통량, 속도, 밀도, 대기 관련 집계 정보 |
| `trajectory.csv` | 개별 차량의 Link 진입·진출 시각과 이동 순서 기반 경로 기록 |

출력 항목과 기록 범위는 시나리오 및 출력 설정에 따라 달라진다.

### 7.2 선택적 교통 통계 출력 활성화

Core Traffic Statistics 기능이 포함된 빌드에서는 기존 실행 명령 앞에 환경변수 `SALT_CORE_TRAFFIC_STATS=1`을 추가하여 Link 상태 및 차량 Census를 수집·저장할 수 있다. `0` 또는 미설정이면 OFF이며, 지원 빌드에서 옵션을 변경하기 위해 소스를 수정하거나 재빌드할 필요는 없다.

```bash
# 기본 실행
python3 scripts/default.py -s data/SALT_202009_00940/SALT_202009_00940.json

# Link/Vehicle 통계 출력 활성화 (호환 빌드 및 입력·출력 경로 설정 후)
SALT_CORE_TRAFFIC_STATS=1 python3 scripts/default.py -s data/SALT_202009_00940/SALT_202009_00940.json
```

위 명령은 환경변수 전달 예시이다. `default.py`의 고정 종료 시각 등은 5.2절에 따라 조정해야 한다. 기존 사용자 실행 스크립트에도 동일하게 적용할 수 있으며, standalone 실행파일을 사용하는 환경에서는 `SALT_CORE_TRAFFIC_STATS=1`을 기존 실행 명령 앞에 동일하게 지정한다.

Python 코드에서 설정할 경우 시뮬레이션 초기화 전에 적용한다.

```python
import os
os.environ["SALT_CORE_TRAFFIC_STATS"] = "1"
import libsalt
```

### 7.3 추가 생성 파일

기존 Scenario의 `outputDir`에 다음 네 파일이 추가된다. 기존 PeriodicOutput 및 Trajectory 출력은 이 옵션으로 변경되지 않는다.

| 파일 | 관측 단위 / 기록 시점 | 주요 내용 |
|---|---|---|
| `LinkState.csv` | Link × 시간창 | 실제 유입·유출, 최초 출발·Link 간 이동·최종 도착, 시작·종료·평균 체류량, Queue 종료 상태 |
| `VehicleState.csv` | 로드된 차량별 / 종료 시점 | 도착 여부, 예정 출발 시각, 실제 출발 여부, 종료 시각, 최종 위치 및 Queue 상태 |
| `NonArrivalByLink.csv` | Link별 / 종료 시점 | 미도착 차량의 물리 위치와 Pending 배정 및 Receiving 대상 분포 |
| `VehicleConservation.json` | 실행별 / 종료 시점 | 로드 차량 모집단의 ARRIVED/RUNNING/UNKNOWN 분할, 보존 여부 및 중복 진단 |

### 7.4 선택적 추가 진단 환경변수

| 환경변수 | 기능 |
|---|---|
| `SALT_CORE_TRAFFIC_STATS=1` | Link 상태 및 차량 Census 출력 (7.3절의 네 파일) |
| `SALT_TRAFFIC_OBSERVABILITY=1` | Timeout/Rollback 등 이벤트 진단 (별도 CSV 설정 및 Coverage 확인 필요) |
| `SALT_LINK_TRAVERSAL_STATS=1` | 지원 조건에서 기존 PeriodicOutput에 Link traversal 통계 컬럼 추가 |

```bash
# 교통 통계와 이벤트 진단 동시 활성화 예시
SALT_CORE_TRAFFIC_STATS=1 SALT_TRAFFIC_OBSERVABILITY=1 python3 scripts/default.py -s data/SALT_202009_00940/SALT_202009_00940.json
```

이벤트 진단 파일 경로는 `SALT_TRAFFIC_OBSERVABILITY_FILE` 등 별도 설정의 영향을 받는다. 세 옵션은 서로 다른 기능이며, Core Traffic Statistics만 활성화한다고 이벤트 진단 CSV나 traversal 컬럼이 자동으로 생성되는 것은 아니다.

### 7.5 실행 중 Link 통계 조회 API

Core Traffic Statistics 및 해당 Getter가 포함된 libsalt 빌드에서는 CSV를 직접 파싱하지 않고 마지막으로 집계가 완료된 Interval의 Link 통계를 조회할 수 있다.

```python
# SALT_CORE_TRAFFIC_STATS=1 설정 및 시뮬레이션 초기화 후
# 최소 한 번의 통계 Interval이 완료된 시점에 호출
link_stats = libsalt.link.getTrafficStats(link_id)  # 실제 Link ID 사용
all_link_stats = libsalt.link.getAllTrafficStats()
```

Getter는 읽기 전용으로, 현재 집계 중인 구간을 강제로 확정하거나 CSV를 Flush하지 않는다. 공개 `Link.h`에서 두 API 선언을 확인할 수 있으나, 배포 바이너리에서의 실행 및 반환 객체의 Python 접근 방식은 별도 확인이 필요하다. 첨부 개발 기준에서는 CSV OFF / API ON 독립 실행이 지원·검증되지 않았으므로 통계 수집을 활성화하여 사용한다.

### 7.6 데이터 해석 및 활용 시 유의사항

- `LinkState`의 `link_inflow`/`link_outflow`는 실제 Link 경계 이동량으로, 라우팅에 의해 할당된 경로 수요 및 PeriodicOutput의 `VehPassed`와 정의가 다르다.
- `mean_resident`는 구간 평균 체류 차량 수이며, `*_q_end`는 구간 종료 시점의 Queue Snapshot이다. 마지막 Partial Window의 실제 길이를 고려한다.
- `NO_PHYSICAL_CELLS`의 NULL 값은 관측된 0과 다르다.
- `VehicleState`의 `population_state=RUNNING`은 미도착 차량 모집단으로, 물리 위치가 없는 Pending 차량도 포함할 수 있다. Pending 배정량을 물리적 도로 점유량으로 해석하지 않는다.
- `VehicleConservation.json`의 보존 판정은 로드된 차량을 대상으로 하며, 원본 입력 전체의 정책 제외·미적재 차량까지 검증하는 것은 아니다.
- 출력 충돌을 방지하기 위해 실행별 별도 출력 디렉터리를 사용한다. 비정상 종료 시 종료 시점 파일이 생성되지 않을 수 있다.
- 통계 옵션은 활성화 후 새로 수행한 시뮬레이션에 적용된다. 기존 CSV에서 자동 복원되는 기능은 아니다.

합성데이터는 교통 혼잡 및 병목 분석, 재난·예외상황 영향 분석, 교통 운영 정책 평가, AI 교통 예측 및 디지털 트윈 연구에 활용할 수 있다.

관련 데이터 저장소: [AIxSIM_Data](https://github.com/AIxSIM/AIxSIM_Data) (접근 권한 필요). 데이터셋별 상세 스키마와 실제 제공 범위는 해당 저장소의 문서를 참조한다.

> 추가 통계 출력과 Getter는 Core 개발 기준에서 구현 및 제한된 범위의 검증이 이루어진 기능이다. 공개 저장소의 정적 라이브러리에서 모든 옵션이 지원되는지, 최신 Core와 정확히 일치하는지에 대한 신규 빌드·실행 검증은 수행하지 않았다.

## 8. 개발 방향 및 배포 범위

AIxSIM ABTS Core의 개발은 이벤트 기반 동적 Connection 관리, 차량·라우팅 API 확장, 실행 성능 계측 및 최적화, 라우터 통합, 차량 이동 기록의 정합성과 교통 병목 진단 기술 개선으로 이어지고 있다.

본 공개 저장소의 지원 범위는 실제 배포된 라이브러리와 인터페이스를 기준으로 판단해야 한다. 내부 개발 단계의 기능 구현·검증 결과가 모든 공개 바이너리에 동일하게 반영되었거나 전체 실행 환경에서 검증되었음을 의미하지 않는다.

## 9. License

본 저장소의 라이선스는 [Apache License 2.0](LICENSE)을 참조한다. 포함된 외부 의존 라이브러리는 해당 라이선스 조건을 따른다.
