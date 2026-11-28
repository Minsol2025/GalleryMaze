# 밤의 도자기 미술관

어두운 21×21 미술관에서 빛 조각 8개를 찾으세요. 조각 2개로 받침대 하나를 사용할 수 있습니다. 받침대 네 곳에 직접 빚은 도자기를 전시하면 미술관 전체가 밝아지고 출구가 열립니다.

## VS Code에서 빌드하기

프로젝트 폴더를 VS Code에서 열고 추천 확장인 **C/C++**과 **CMake Tools**를 설치합니다. C++17 컴파일러, CMake 3.21 이상, OpenGL/GLU, freeglut가 필요합니다.

### Windows (PowerShell)

MSVC가 필요합니다. Visual Studio Build Tools 설치 시 **C++를 사용한 데스크톱 개발** 워크로드를 선택합니다. Git과 CMake를 PATH에 추가한 뒤, 아래 명령의 vcpkg 경로를 설치한 위치에 맞춥니다.

```powershell
# vcpkg가 없다면 최초 한 번 실행
git clone https://github.com/microsoft/vcpkg.git "$env:USERPROFILE/vcpkg"
& "$env:USERPROFILE/vcpkg/bootstrap-vcpkg.bat"

& "$env:USERPROFILE/vcpkg/vcpkg.exe" install freeglut:x64-windows
cmake -S . -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$env:USERPROFILE/vcpkg/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Release
.\build\Release\GalleryMaze.exe
```

실행 파일 폴더에 `maze.txt`와 `models/`가 자동 복사됩니다. 다른 PC에 옮길 때 실행 파일, `freeglut.dll`, 맵, 모델 폴더를 같이 복사합니다. DLL이 빌드 폴더에 없다면 vcpkg의 `installed/x64-windows/bin/`에서 가져옵니다.

### Ubuntu / Debian

```bash
sudo apt install g++ cmake libglut-dev libglu1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/GalleryMaze
```

OpenGL 창을 띄울 수 있는 그래픽 세션에서 실행합니다. VS Code에서는 빌드 후 CMake Tools의 **Run Without Debugging**으로 `GalleryMaze`를 실행할 수 있습니다.

## 조작

| 화면 | 입력 | 동작 |
| --- | --- | --- |
| 시작·클리어 | Enter | 시작 또는 재시작 |
| 미로 | W, S 또는 ↑, ↓ | 전진·후진 |
| 미로 | A, D | 좌우 이동 |
| 미로 | ←, → | 회전 |
| 미로 | 마우스 왼쪽 버튼 또는 휠 버튼을 누른 채 드래그 | 좌우 및 위아래 둘러보기 |
| 미로 | Tab | 조각 2개를 가지고 빈 받침대에 접근하면 공방 열기 |
| 공방 | 클릭, 드래그, 우클릭 | 윤곽에 점 추가, 이동, 삭제 |
| 공방 | C, F, G, [, ] | 보간 방식, 법선 모드, 와이어프레임, 회전 각도 |
| 공방 | 1, 2, 3 | 백자, 청자, 흑유 색상 |
| 공방 | Enter | 높이가 다른 점을 2개 이상 찍고 굽기. 1초 뒤 전시 |
| 공방 | Tab | 초안을 버리고 미로로 돌아가기 |
| 전체 | Esc | 종료 |

왼쪽 하단 미니맵에서 전체 벽과 통로를 확인할 수 있습니다. 하늘색 화살표는 플레이어의 위치와 방향을 나타냅니다. 노란 점은 남은 조각, 보라색과 초록색 점은 각각 빈 받침대와 채운 받침대입니다. 출구는 닫혔을 때 빨간색, 열리면 초록색으로 표시됩니다. W와 S는 보는 방향을 기준으로 바닥에서 이동합니다.

## 소스 구성

- `Game.hpp/.cpp`의 `Maze`가 배치와 벽 정보를 읽습니다. `Game::update`가 이동, 충돌, 수집, 클리어 판정을 처리합니다. `usablePedestal`, `place`, `radius`로 상호작용과 조명을 연결합니다.
- `Modeler.hpp/.cpp`의 `begin`, `key`, `mouse`, `drag`, `update`가 공방 입력과 SOR 메시 생성을 담당합니다. `getMesh`와 `getColor`로 받침대별 작품을 가져옵니다.
- `Gallery.hpp/.cpp`의 `initialize`가 벽과 바닥 텍스처를 생성하고 `draw`가 카메라, 조명, 미로, 작품과 화면 안내를 그립니다.
- `main.cpp`가 freeglut 콜백, 프레임 시간, 화면 전환, 실행 파일 기준의 리소스 경로를 관리합니다.
- `models/*.dat`의 각 줄은 오름차순 높이의 `반지름 높이` 두 값입니다. 게임이 읽어서 Y축 기준으로 회전시킵니다.

첨부 기획의 게임 규칙을 적용한 독립 프로젝트입니다. 소스와 리소스를 제공합니다. 플레이어 작품은 현재 플레이 중 메모리에 보관합니다.
