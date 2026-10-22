# 게임 리소스

현재 월드 렌더링은 `../../Resource/Ashfall_Kit`의 FBX를 변환한 `Models/*.obj`를 사용한다. 주인공은 Bastion, 경비병은 Bastion, 관리자와 생존자는 각각 Unbound/Scavenger, 적은 Razorling/Spitter의 LOD2 외형이다. 집은 벽·지붕 모듈을 조합했고 도로·바닥·잔해·마을 소품도 같은 팩에서 가져왔다. UV 아틀라스 색을 면별로 베이크해 런타임에서 원본 PNG 파일이나 FBX 로더는 필요하지 않다.

메시는 `Tools/export_ashfall.py`로 재생성한다. Blender 4.5에서 `blender -b -t 1 --python Tools/export_ashfall.py`를 실행하면 원본 FBX는 변경하지 않고 `Assets/Models`의 OBJ만 갱신된다. 렌더러는 FBX의 Idle·Walk·Run·Attack·Hit 클립을 여러 정적 자세로 베이크해 2.5D 화면에 재생한다. 실시간 스켈레탈 보간은 아니며, 8방향 회전별 투영 결과를 캐시한다. 바닥과 도로는 원본 색을 사용한 2삼각형 타일로 경량화했다.

아래 내용은 이전 스프라이트 제작 기록이며 게임 실행에는 필요하지 않다.

2026-09-09, 내장 imagegen 도구로 제작. 사용자가 첨부한 후드·방독면·장총 컨셉을 참고해 새로 제작했다. 게임 코드에서 실제로 사용하는 파일은 아래 두 PNG다.

| 파일 | 구성 | 투명 처리 |
|---|---|---|
| warden-walk.png | 887×1774, 4열×8행, 방향별 걷기 4프레임 | RGB 이미지의 자홍색 배경을 스프라이트 셰이더에서 컬러 키로 제거 |
| zombie-walk.png | 1254×1254, 4열×4행, 방향별 걷기 4프레임 | 생성된 원본 RGBA 알파 유지 |

주인공 행 순서: 남, 남서, 서, 북서, 북, 북동, 동, 남동. 좀비 행 순서: 남, 서, 북, 동. 이미지 원본은 수정 없이 복사했으며 런타임에서 정규화 UV로 프레임을 선택한다. 셀 경계의 이웃 프레임 샘플링을 줄이도록 UV에 작은 여백을 적용했다.

대기에는 걷기 시트의 중립 프레임을 사용한다. 공격은 별도 이미지 시트가 아니라 발사·반동·발광으로 표현한다. 생성 이미지의 프레임별 발 위치와 무기 포즈는 실제 실행 후 추가 조정할 수 있다.

빌드 시 MSBuild CopyTutorialAssets 타깃이 Assets 전체를 실행 파일 옆으로 복사한다. PNG는 Windows Imaging Component로 읽으며 외부 이미지 라이브러리 설치가 필요 없다.

## 최종 제작 프롬프트

### 주인공 생성

Generate a production 2D pixel-art animation sprite atlas based on the attached character reference. Reference is character design only, DO NOT copy the reference sheet arrangement or labels. Dark charcoal hood, gas mask with circular filters, bronze trim, long split armored coat, backpack tanks, boots, long rifle converted to pale cyan plasma rifle. Traditional high-angle quarter-view 2.5D RPG. Single transparent PNG atlas, exactly 4 columns by 8 rows, no labels, no text, no grids, no frames, no floor, no shadows, no background. Ideally 1024 x 2048 canvas, 256x256 equal cells. Each cell contains exactly one entire same-sized character, all feet anchored at 82% cell height and center x. Fill 72% of cell height leaving safety margin including rifle. Rows in this exact order: 1 south/front, 2 southwest, 3 west, 4 northwest/back-left, 5 north/back, 6 northeast/back-right, 7 east, 8 southeast. Each row has a four-frame walk cycle: left foot forward, passing neutral feet, right foot forward, passing neutral. Rifle held ready in ALL frames. Each row strictly same direction and scale, legs/coat hems visibly alternate for walking animation; body design and weapon consistent. Hard pixel edges, detailed hand-pixel-art feel, muted blue-gray cloth and armor, brass piping, pale cyan eye lenses and plasma coils. The supplied reference has repeated EAST; ignore those labels and make all EIGHT UNIQUE directions exactly. Transparent background actual alpha essential, no checkerboard painted in.

### 주인공 배경·방향 수정

Edit this sprite atlas for direct game use. Preserve exact four-column eight-row grid, all characters, animation poses, scale and layout. REPLACE the entire checkerboard background with perfectly flat uniform pure magenta #FF00FF, no gradients or shadows. All empty pixels including gaps must be pure magenta for color-key transparency. No checkerboard remains. Correct row TWO only: all four characters should face SOUTHWEST (front-left, guns pointing screen LEFT), mirror their existing front-right orientation while preserving design. Row EIGHT remains front-right/SOUTHEAST. Other rows stay unchanged. No labels or text. Keep hard edges. Output PNG.

### 좀비 생성

Create a game-ready 2D pixel-art zombie walk animation atlas for a dark ruined industrial quarter-view RPG. Exactly FOUR columns and FOUR rows, 1024x1024 square, 16 evenly spaced equal 256x256 cells. One full-body zombie in every cell, identical scale and consistent pale gray-green rotting skin, torn charcoal coat and faded military fatigues, hunched posture, outstretched arms, small orange diseased eyes. No weapons. High-angle 2.5D quarter-view pixel art, detailed readable silhouette, not photorealistic. Rows EXACT: row1 facing SOUTH/front; row2 facing WEST/left; row3 facing NORTH/back; row4 facing EAST/right. Four columns in each row are walking left foot forward / passing / right foot forward / passing. Feet stable near bottom center at 92% cell height, full body within each cell with safe margins. Entire background perfectly flat pure magenta #FF00FF for runtime color key, no checkerboard, no shadows, no captions, no text, no grid lines. Muted dark steel-gray clothing, skin gray-green, strong dark outlines. Match classic hand-rendered isometric sprites.

프롬프트가 요청한 치수·배경과 실제 산출물에 차이가 있어, 위 표에 실제 PNG 치수와 알파 형식을 따로 기록했다.
