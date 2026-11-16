# 얼음총 4분면 시안

- 프로젝트: CH4 YOINK
- 날짜: 2026-11-16
- 결과: `ice_blaster_quad_20261116_v1.png`
- 참고: 사용자가 선택해 Meshy로 뽑았다고 알려준 노란 전격 총의 기존 이미지.
- 사용자 요청: 전격 총과 비슷한 얼음총을 Meshy에서 만들 수 있도록 4분면 이미지로 제작.
- 제작: 내장 이미지 생성 도구로 만든 앞 사선·옆면·정면·뒤 사선 시안. 후면의 눈꽃과 측면 표시를 다른 방향과 맞추는 편집을 한 차례 적용함.
- 확인: 시각적으로 네 구역의 외형·색상·총구와 옆면 표시를 확인함.
- 미확인: 동일한 3D 모델에서 회전해 렌더링한 결과가 아니므로 각도별 기하학적 정합성, Meshy 변환 결과와 게임 내 적용 상태는 미확인.

## 최초 생성 프롬프트

```text
Create one 2-by-2 four-view concept sheet for Meshy, featuring ONE SAME fictional nonfunctional low-poly ice blaster game prop in every quadrant. The supplied image is the existing yellow electric game prop and the visual design reference. Create its ICE variant as a matching sibling in the same prop family: preserve its recognizable compact chunky pistol silhouette, body dimensions, mild faceted bevels, oversized dark charcoal grip, trigger guard, top block, and single broad round open muzzle. Replace the warm yellow outer housing with soft ice-blue and cool turquoise large matte color blocks, replace the side lightning emblem with a small simple embossed white snowflake, and use a pale icy-cyan muzzle rim and indicator. Make it visibly ice themed through restrained colors and the snowflake, no extraneous frost or spikes. The same object, not four different design options.
Show exactly four complete isolated views, each one distinct and equally large within its own quadrant with ample blank margin:
top left: front three-quarter view like the reference with front pointing to left;
top right: exact side profile of the same decorated side, front points left;
bottom left: straight-on front showing one round dark open muzzle, centered body and grip;
bottom right: rear three-quarter view, closed rear face nearest camera, front points away left; same existing body and grip, unseen back simple and solid.
Keep proportions, colors, component positions, muzzle rim, snowflake and indicator consistent between views, as if rotating one 3D model. At the front and rear views naturally hidden side decorations are not duplicated. Off-white solid studio backdrop, soft even illumination, very faint shadow. Cute simple low-poly videogame prop asset render, soft matte materials, visible polygon facets and gently beveled corners, matching the reference. No people, hands, multiple objects in a cell, floating snow or ice crystals, mist, particles, cables, electrodes, lasers, active firing effects, ammunition, text, numbers, labels, watermark, frames or grid lines. One image with four separate views, not a selection of variants.
```

## 후면 표시 보정 프롬프트

```text
Precisely edit this existing 4-quadrant turnaround image of one stylized ice-blue low-poly game prop. Preserve all four existing views, camera angles, arrangement, proportions, colors, open muzzle, background, lighting, and every part. The top-left and top-right views are the source of truth for the SAME object's side decorations.
Change ONLY the currently plain turquoise visible side of the object in the bottom-right rear three-quarter quadrant. Add the same small white embossed snowflake near the front and the same small cyan rectangular side indicator nearer the back, in the same order and positions along the body as the top-left and top-right views. Fit both to the rear three-quarter perspective and its visible turquoise side panel. Ensure the snowflake and indicator are fully on that side panel, distinct, and do not add other details.
Keep every other pixel region, every other quadrant, silhouette and part unchanged as much as possible. Exactly four isolated views, no additional objects, no text, no labels, no floating effects, no wires, no added openings. This is purely fictional nonfunctional videogame prop concept art.
```

