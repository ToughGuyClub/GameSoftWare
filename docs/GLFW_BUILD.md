# GLFW 전환 및 빌드

## 지원 환경

Windows 10/11, Visual Studio 2022의 **C++를 사용한 데스크톱 개발**, MSVC v143,
Windows 10 또는 11 SDK, OpenGL 3.3 이상을 지원하는 그래픽 드라이버가 필요합니다.
Win32/x64, Debug/Release를 지원합니다. 다른 Windows PC에서도 저장소 전체를 복사하면
외부 라이브러리 다운로드 없이 빌드할 수 있도록 GLFW 3.4와 GLEW 2.1.0 소스를 포함했습니다.
GDI/WIC, Winsock, Windows 캐시 경로가 남아 있으므로 Linux/macOS 포팅은 포함하지 않습니다.

## 기존 Visual Studio 빌드

`BaseProject_SE`의 기존 솔루션을 열어 SimpleGame 프로젝트를 빌드합니다.
GLFW와 GLEW의 C 소스도 함께 컴파일됩니다. 별도 라이브러리 설치나 DLL 복사가 필요 없습니다.
이전 빌드가 남아 있는 환경에서는 처음에 **솔루션 다시 빌드**를 권장합니다.
성능 비교는 동일한 해상도와 Release x64 구성에서 진행합니다.

## CMake 빌드 (선택)

CMake 3.20 이상을 설치하고 저장소 루트에서 실행합니다.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target SimpleGame
cmake --install build --config Release --prefix dist
```

32비트는 별도 폴더에 `-A Win32`로 구성합니다. Debug는 `--config Debug`를 사용합니다.
VS의 구성 요소에서 CMake 도구를 설치한 경우 저장소 폴더를 직접 열 수도 있습니다.

GLFW/GLEW 및 MSVC 런타임은 정적으로 연결합니다. `freeglut.dll`, `glfw3.dll`,
`glew32.dll`은 사용하지 않습니다. Windows 시스템 DLL과 GPU 드라이버는 운영체제에서 제공합니다.
배포할 때는 EXE와 함께 **Assets, Monitor, licenses 폴더 전체**를 전달합니다.
Assets/Models의 OBJ는 미리 변환된 리소스이므로 실행 PC에 Blender가 필요 없습니다.
이전 출력 디렉터리에 남아 있는 GLUT/GLEW DLL은 새 실행 파일에서 참조하지 않습니다.

## 동작 보존 및 변경 사항

- OpenGL 3.3 Core, 1280×800 논리 화면, HDR/블룸/셰이더/정렬/폰트 아틀라스 유지.
- GLFW framebuffer 크기로 viewport 갱신. 마우스 논리 좌표를 framebuffer 픽셀로 변환해 DPI 배율 보정.
- WASD 및 기존 영문/숫자 조작, Escape/Enter, 좌클릭, F8/F9 유지. 키 반복은 무시합니다.
- 포커스 상실 시 키와 공격 입력을 해제합니다. F9 백그라운드 시뮬레이션 정책 유지.
- 16 ms 목표 주기와 최대 dt 50 ms 유지. 이벤트 대기로 CPU의 바쁜 대기를 피합니다.
  swap interval은 0으로 지정해 타이머 제한과 VSync의 이중 대기를 피합니다.
  드라이버가 강제로 적용하는 VSync 설정에 따라 실제 FPS는 달라질 수 있습니다.
- 최소화 중에는 렌더링을 건너뛰며, 시뮬레이션은 기존 포커스/F9 정책을 따릅니다.
- 모니터 서버와 GPU 자원을 정리한 다음 GLFW 창과 컨텍스트를 종료합니다.
- 기존 맑은 고딕 사용 시 한글 렌더링 경로 유지. 미설치 PC에서는 동봉된 OFL 글꼴
  Nanum Gothic을 프로세스 전용으로 등록합니다. 대체 글꼴은 글자 폭/모양이 다를 수 있습니다.

## 검증 범위와 실행 확인

전환 작업에서는 사용자 요청에 따라 게임 빌드/실행을 수행하지 않았습니다.
소스 경로, 프로젝트 XML, 공급 소스 체크섬, 링크 설정 및 GLUT 참조 제거를 정적으로 확인했습니다.
실제 성능과 화면 동일성은 빌드 후 확인해야 합니다.
정적 검사는 저장소 루트에서 `python tools/verify_dependencies.py`로 다시 실행할 수 있습니다.
모델 `.obj`가 컴파일 산출물용 ignore 규칙에 걸리던 문제도 예외 처리하여 저장소에 포함될 수 있게 했습니다.

1. Release x64 실행: WASD, 좌클릭, E, C, 1/2/3, M, H, Escape/Enter 확인.
2. F8 모니터, F9 백그라운드 진행, Alt+Tab 후 이동/공격이 고착되지 않는지 확인.
3. 창 크기 변경, 최대화, 100%/150%/200% 배율에서 조준점과 마우스 일치 확인.
4. 한글 대화/메뉴/미니맵, 조명·그림자·블룸, 애니메이션을 동일 장면에서 비교.
5. 기존 `[성능 ms/프레임]` 로그와 FPS를 같은 구성·맵·카메라에서 비교.
6. 새 배포 폴더에서 실행하여 과거 출력 폴더의 DLL에 의존하지 않는지 확인.

공식 참고: https://www.glfw.org/docs/3.4/input_guide.html,
https://www.glfw.org/docs/3.4/window_guide.html,
https://www.glfw.org/docs/3.4/compile_guide.html
