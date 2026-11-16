# 얼음총 개별 각도 이미지

- 프로젝트: CH4 YOINK
- 날짜: 2026-11-16
- 사용자 요청: 4분면을 앞 사선·옆면·정면·뒤 사선으로 각각 따로 구분하고, 기존 전격 총 문구에 맞춘 Meshy용 얼음총 프롬프트를 작성함.
- `01_front_threequarter.png`: 앞 사선
- `02_side.png`: 옆면
- `03_front.png`: 정면
- `04_rear_threequarter.png`: 뒤 사선
- 네 파일은 4분면 원본의 각 구역을 바탕으로 내장 이미지 생성 도구로 별도 생성했음. 단순 잘라내기가 아니며, 색·형태에 미세한 차이가 날 수 있음.
- 원본이 동일 3D 모델을 회전해 렌더링한 이미지가 아니므로 3D 형상 정합성과 Meshy 변환 결과는 미확인.

## Meshy용 프롬프트

```text
Create a stylized low-poly ice pistol matching the reference images and the compact, chunky silhouette of the yellow electric stun pistol. Preserve the short ice-blue and turquoise body, charcoal grip and trigger guard, and pale cyan trigger.

The single circular muzzle must remain visibly open, with a pale icy-cyan ring and dark gray trim. Preserve the raised white snowflake symbol and the cyan side indicator.

Use broad, clean, matte color areas and softly beveled edges. Keep the trigger-guard opening clear.

No wires, tether, exposed electrodes, floating ice crystals, particles, firing effects, extra attachments, text, logos, hands or characters.
```

## 각 방향 이미지 편집 프롬프트

### 01_front_threequarter

```text
Use case: precise-object-edit. The attached image is a four-view sheet of the SAME fictional nonfunctional low-poly ice game prop. Extract ONLY the top-left quadrant, showing the front three-quarter, muzzle pointing left and slightly toward viewer, white snowflake and cyan indicator on the visible side. Make ONE standalone image of this EXACT object at this exact angle. Preserve its blue and turquoise body, same color pattern, snowflake, cyan indicator where visible, circular open muzzle with pale icy rim, charcoal grip, curved cyan trigger and trigger guard, bevels and proportions. Keep any component naturally hidden in this view hidden. Do not add, remove or redesign parts. Match original lighting and smooth matte style. Center the whole object on a clean off-white background with comfortable empty margins; enlarge it to fill most of the canvas. No other views, no other objects, no text, no borders, no watermarks, no snowflakes floating in air, no wires, no visual effects or mechanisms.
```

### 02_side

```text
Use case: precise-object-edit. The attached image is a four-view sheet of the SAME fictional nonfunctional low-poly ice game prop. Extract ONLY the top-right quadrant, showing the exact side profile, muzzle pointing left, snowflake and cyan indicator on the visible side. Make ONE standalone image of this EXACT object at this exact angle. Preserve its blue and turquoise body, same color pattern, snowflake, cyan indicator where visible, circular open muzzle with pale icy rim, charcoal grip, curved cyan trigger and trigger guard, bevels and proportions. Keep any component naturally hidden in this view hidden. Do not add, remove or redesign parts. Match original lighting and smooth matte style. Center the whole object on a clean off-white background with comfortable empty margins; enlarge it to fill most of the canvas. No other views, no other objects, no text, no borders, no watermarks, no snowflakes floating in air, no wires, no visual effects or mechanisms.
```

### 03_front

```text
Use case: precise-object-edit. The attached image is a four-view sheet of the SAME fictional nonfunctional low-poly ice game prop. Extract ONLY the bottom-left quadrant, showing the straight-on front view, round dark open muzzle in center, grip centered below. Make ONE standalone image of this EXACT object at this exact angle. Preserve its blue and turquoise body, same color pattern, snowflake, cyan indicator where visible, circular open muzzle with pale icy rim, charcoal grip, curved cyan trigger and trigger guard, bevels and proportions. Keep any component naturally hidden in this view hidden. Do not add, remove or redesign parts. Match original lighting and smooth matte style. Center the whole object on a clean off-white background with comfortable empty margins; enlarge it to fill most of the canvas. No other views, no other objects, no text, no borders, no watermarks, no snowflakes floating in air, no wires, no visual effects or mechanisms.
```

### 04_rear_threequarter

```text
Use case: precise-object-edit. The attached image is a four-view sheet of the SAME fictional nonfunctional low-poly ice game prop. Extract ONLY the bottom-right quadrant, showing the rear three-quarter view, flat blue rear face closest to the viewer, muzzle pointing away left; snowflake and cyan indicator on the visible side. Make ONE standalone image of this EXACT object at this exact angle. Preserve its blue and turquoise body, same color pattern, snowflake, cyan indicator where visible, circular open muzzle with pale icy rim, charcoal grip, curved cyan trigger and trigger guard, bevels and proportions. Keep any component naturally hidden in this view hidden. Do not add, remove or redesign parts. Match original lighting and smooth matte style. Center the whole object on a clean off-white background with comfortable empty margins; enlarge it to fill most of the canvas. No other views, no other objects, no text, no borders, no watermarks, no snowflakes floating in air, no wires, no visual effects or mechanisms.
```

