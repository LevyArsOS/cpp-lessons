# Matemática SIMD & Transformação em Lote de Pontos 3D

## Índice

1. [Visão Geral](#visão-geral)
2. [AoS Horizontal vs. Lanes SoA Verticais](#aos-horizontal-vs-lanes-soa-verticais)
3. [Broadcast da Matriz & Loop de Cauda](#broadcast-da-matriz--loop-de-cauda)
4. [Abordagem Ingênua: AoS Escalar & SoA Sem Vetorização](#abordagem-ingênua-aos-escalar--soa-sem-vetorização)
5. [Abordagem Otimizada: Intrínsecos SIMD em SoA](#abordagem-otimizada-intrínsecos-simd-em-soa)
6. [Resultados do Benchmark](#resultados-do-benchmark)
7. [Armadilhas Comuns](#armadilhas-comuns)
8. [Diagnóstico e Profiling](#diagnóstico-e-profiling)
9. [Resumo](#resumo)

---

## Visão Geral

Transformar 100.000 pontos 3D por uma matriz afim $4 \times 4$ um float por vez desperdiça 75% (SSE2/NEON) a 87,5% (AVX2) de cada registrador vetorial da CPU. Armazenar coordenadas em **Structure of Arrays (SoA)** permite transformar 4 ou 8 pontos por instrução.

Esta lição compara três caminhos em 100.000 pontos x 100 iterações:

- `transform_points_aos_scalar`: Loop escalar ingênuo sobre `Vec3{x, y, z}`.
- `transform_points_soa_aligned_scalar`: Loop escalar em SoA (mostra como aliasing de ponteiro trava auto-vetorização no `-O2`).
- `transform_points_soa_simd`: Intrínsecos portáteis `#if defined(__AVX2__)` / `__SSE2__` / `__ARM_NEON` / fallback escalar com loop de cauda.

---

## AoS Horizontal vs. Lanes SoA Verticais

```mermaid
flowchart LR
    A["AoS Vec3[]: [x0 y0 z0 | x1 y1 z1] -> exige shuffles/horizontal adds"] --> R1["Escalar / alto custo de shuffle"]
    S["SoA: x[0..3], y[0..3], z[0..3]"] --> R2["__m128 SSE2 / float32x4_t NEON (4 pontos/instr)"]
    S --> R3["__m256 AVX2 (8 pontos/instr)"]
```

Com arrays SoA, cada `_mm_loadu_ps(ix + i)` carrega 4 valores consecutivos de `x` diretamente no registrador, prontos para multiplicações e somas verticais sem shuffles.

---

## Broadcast da Matriz & Loop de Cauda

Antes do loop, cada coeficiente da matriz é replicado em todas as lanes do registrador (`_mm_set1_ps(m[0])`). Ao final do loop SIMD (`i + 4 <= count` ou `i + 8 <= count`), um loop escalar curto trata o resto `count % width` para tamanhos como `100.003` ou `7`.

---

## Abordagem Ingênua: AoS Escalar & SoA Sem Vetorização

```cpp
for (size_t i = 0; i < count; ++i) {
    const float px = in_pts[i].x, py = in_pts[i].y, pz = in_pts[i].z;
    out_pts[i].x = m[0] * px + m[1] * py + m[2] * pz + m[3];
    out_pts[i].y = m[4] * px + m[5] * py + m[6] * pz + m[7];
    out_pts[i].z = m[8] * px + m[9] * py + m[10] * pz + m[11];
}
```

Mesmo em `transform_points_soa_aligned_scalar`, sem `__restrict__` o GCC `-O2` assume conservadoramente que `out_pts` pode sobrepor `in_pts`, impedindo auto-vetorização e ficando mais lento (`27,27 ms`) que `AoS Scalar` (`9,99 ms`).

---

## Abordagem Otimizada: Intrínsecos SIMD em SoA

```cpp
#elif defined(__SSE2__)
    const __m128 m00 = _mm_set1_ps(m[0]), m01 = _mm_set1_ps(m[1]), m02 = _mm_set1_ps(m[2]), m03 = _mm_set1_ps(m[3]);
    const __m128 m10 = _mm_set1_ps(m[4]), m11 = _mm_set1_ps(m[5]), m12 = _mm_set1_ps(m[6]), m13 = _mm_set1_ps(m[7]);
    const __m128 m20 = _mm_set1_ps(m[8]), m21 = _mm_set1_ps(m[9]), m22 = _mm_set1_ps(m[10]), m23 = _mm_set1_ps(m[11]);

    for (; i + 4 <= count; i += 4) {
        const __m128 px = _mm_loadu_ps(ix + i);
        const __m128 py = _mm_loadu_ps(iy + i);
        const __m128 pz = _mm_loadu_ps(iz + i);

        _mm_storeu_ps(ox + i, _mm_add_ps(_mm_add_ps(_mm_mul_ps(m00, px), _mm_mul_ps(m01, py)), _mm_add_ps(_mm_mul_ps(m02, pz), m03)));
        _mm_storeu_ps(oy + i, _mm_add_ps(_mm_add_ps(_mm_mul_ps(m10, px), _mm_mul_ps(m11, py)), _mm_add_ps(_mm_mul_ps(m12, pz), m13)));
        _mm_storeu_ps(oz + i, _mm_add_ps(_mm_add_ps(_mm_mul_ps(m20, px), _mm_mul_ps(m21, py)), _mm_add_ps(_mm_mul_ps(m22, pz), m23)));
    }
#endif
```

---

## Resultados do Benchmark

Medido com `build/SimdMath_benchmark` (GCC 13.3 `-O2`, backend padrão x86-64 SSE2 4 lanes, 100.000 pontos x 100 iterações):

| Caminho | Tempo (ms) | Speedup vs AoS Escalar |
|---|---:|---:|
| `AoS Scalar` | 9,99 | 1,00x |
| `SoA Scalar` | 27,27 | 0,37x |
| `SoA SIMD` (`SSE2`, 4 lanes) | 4,30 | 2,33x |

---

## Armadilhas Comuns

1. **Somas horizontais em AoS**: Empacotar `x, y, z` no mesmo registrador força instruções `_mm_hadd_ps` caras. Prefira SoA em lotes.
2. **Esquecer o loop de cauda**: Avançar `i += 4` ou `i += 8` sem tratar o resto perde elementos ou acessa fora dos limites.
3. **Penalidade AVX-para-SSE**: Misturar AVX2 (256-bit) com SSE legado sem `_mm256_zeroupper()` (gerado automaticamente por GCC/Clang modernos) pode causar stalls em CPUs Intel antigas.

---

## Diagnóstico e Profiling

- **ASan/UBSan (`./scripts/check`)**: Confirma que o loop de cauda (`0`, `1`, `7`, `100.000`, `100.003`) nunca lê nem escreve fora do buffer.
- **`objdump -d` / `-fopt-info-vec`**: Verifique se `mulps`/`addps` (SSE2) ou `vmulps`/`vaddps` (AVX2) foram emitidos.

---

## Resumo

| Caminho | Largura do Registrador | Risco de Aliasing | Tempo (100k x 100) |
|---|---|---|---:|
| `AoS Scalar` | 32-bit (1 lane) | Baixo | 9,99 ms |
| `SoA Scalar` | 32-bit (1 lane) | Alto sem `__restrict__` | 27,27 ms |
| `SoA SIMD` (SSE2) | 128-bit (4 lanes) | Contornado via intrínsecos | 4,30 ms (`2,33x` / `6,34x`) |
