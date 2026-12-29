# CS2 .opt Mesh Notes — para Auto-Wall / Penetration

Generated from live `bm=` debugging + offline .opt analysis.

## Estructura del .opt (convert_map.py)

- `numMeshes` (size_t), luego por mesh: `numTris` (size_t) + 3×Vector3 por triángulo.
- **El ÚLTIMO mesh = `m_hulls`**: todos los objetos de colisión tipo caja/prop
  (crates, puertas, metal). Es el candidato natural para geometría penetrable.
- No hay materiales ni flags de penetración — solo triángulos.

## skipMeshMask (proyectiles)

Bits 0-31 = full skip, bits 32-63 = edge-filter (>1200u). Ver `grenade_sim.h`.

## Regla general (confirmada en juego — Ancient)

**La capa "colisiones" solo contiene límites/clip del mapa.** La geometría
real (paredes, pisos, props) siempre existe en OTROS meshes — por eso el
full-skip de la capa de colisiones es seguro en todos los mapas.
Verificación offline: los tris "únicos" de esos meshes son mayormente
caras grandes (mediana 239-576u, muchos >400u) = clip, no props.

## Datos por mapa (bm observados en juego)

### Mirage (9 meshes)
- bm0: paredes (mundo)
- bm2: **clip/límites del mapa** → SKIP (mezcla clip + algo de props)
- bm3: objetos extra
- bm5: piso de madera del palace (único visto)
- bm7: skybox → SKIP
- bm8: **hulls — objetos atravesables por balas** ✓

### Dust2 (7 meshes)
- bm1: **clip/límites + geo duplicada** → SKIP (cajas invisibles ~384-608u)
- bm3: paredes sólidas
- bm5: skybox shell → SKIP
- bm6: **hulls — objetos atravesables por balas** ✓

### Inferno (10 meshes)
- bm0: **TODO lo visible — paredes sólidas Y objetos atravesables por balas
  mezclados en el mismo mesh** → auto-wall NO puede distinguir penetrable
  por mesh en este mapa; haría falta material/grosor por superficie.
- bm4: **"colisiones" — clip mezclado con geo duplicada** (87% dup) → SKIP
- bm8: skybox shell → SKIP
- bm9: hulls (último)

### Nuke (12 meshes)
- bm0: paredes (+ posiblemente atravesables también)
- bm1: **"colisiones" — clip layer** (91% dup) → SKIP
- bm9, bm10: **NO skip — geo real única**
- bm11: **hulls — objetos de metal; ALGUNOS atravesables, otros no**
- **PUERTAS: la predicción las atraviesa aunque no estén skipeadas —
  probablemente son entidades dinámicas (func_door), no están en el .opt.
  Requeriría colisión por entidad para arreglarlo.**

### Anubis (10 meshes)
- bm1, bm5: paredes rígidas; **bm1 también aparece en puertas atravesables**
- bm7: **"colisiones" — clip layer** (76% dup, 24% único — el más riesgoso) → SKIP
- bm8: skybox shell → SKIP
- bm9: **posible relación con objetos atravesables (sin confirmar)**

### Cache (12 meshes)
- bm0: paredes
- bm3: **"colisiones" — clip layer** (89% dup) → SKIP
- bm10: skybox shell → SKIP
- bm11: hulls (último)
- bm2, bm5: **posibles objetos atravesables (sin confirmar)**
- **PERF: cache.opt pesa 57MB (~1.6M tris) — los raycasts por tick de la
  simulación son el cuello de botella. Se mitigó con throttles (predicción
  30Hz, trayectoria enemiga 4Hz); si sigue mal, unificar los BVH por mesh
  en uno solo reduciría ~12 traversals a 1 por raycast.**

### Ancient (10 meshes)
- bm0: **colisiones/límites → FULL SKIP** (verificado: bm=1 reporta las
  paredes reales, bm=0 solo daba falsos impactos clip; en los puntos de
  fallo solo había 2 tris clip de m0 vs ~300 tris reales en m1).
- bm1: **paredes / piso (geometría real detallada)**
- bm9: **hulls — objetos atravesables por balas** ✓

#### Regenerar clip_tris_ancient.h
1. Cargar `ancient.opt` (formato: size_t numMeshes, por mesh size_t numTris + 9 floats/tri).
2. Candidatos: tris de mesh 0 con max-edge en (250, 1300).
3. Clustering union-find por centroide a <120u; quedarse con componentes de 8-80 tris.
4. Excluir componentes planos (z-extent del centroide < 40).
5. Key = `((round(cx)+32768)<<32) | ((round(cy)+32768)<<16) | (round(cz)+32768)`
   con centroide = promedio de vértices; ordenar y emitir como
   `kAncientClipTriKeys[]` + count.

## Auto-wall (PenetrableMeshMaskForMap en grenade_sim.h)

- "Atravesable por balas" ≈ hulls (último mesh) + algunos props en meshes mundo.
- **Inferno es el caso problemático**: bm0 mezcla sólido y penetrable — el
  mesh no basta; haría falta grosor/material por triángulo o surface data
  del juego en memoria (CPhysCollide surface props).
- **Nuke igual**: bm0/bm11 mezclan metal penetrable con geo sólida.
- El `.opt` no distingue penetrable/sólido — para auto-wall real haría falta
  `.vphys` (materiales) o surface data del juego en memoria.
- Mapas sin .opt (reserve/workshop): exportar `.vphys` con Source2Viewer-CLI
  y correr `convert_map.py <file.vphys> <map_name>`.

### Mesh penetrable por mapa (auto-wall implementado)

| Mapa | Meshes penetrables | Estado |
|---|---|---|
| mirage | m8 + **m2 + m5** | ✓ m8 hulls; m2 = clip/props layer (también en skipMask — el trace de penetración lo des-skipea); m5 = palace wood/props. Reportado por usuario: objetos atravesables usan bm2/bm5. Riesgo: props sólidos dentro de m2/m5 → falsos wallbangs; clip crossings pueden comer el budget de 4 pasos |
| dust2 | m6 | ✓ máscara activa |
| anubis | m9 | ✓ máscara activa (bm9 "posible" — probar) |
| cache | m11 + **m2 + m5** | ✓ m11 hulls + m2/m5 añadidos por analogía con mirage (sin confirmar — revertir si hay falsos wallbangs) |
| ancient | m9 | ✓ máscara activa |
| inferno | — | ✗ bm0 mezcla sólido+penetrable |
| nuke | — | ✗ bm0/bm11 mezclan |

`VisCheck_CanPenetrate` usa el skipMeshMask de proyectiles + hasta 4 cruces
de superficie penetrable, span total ≤220u. Resultados cacheados 60ms.
