# Serialização Binária Zero-Copy com `std::span` em C++20

## Índice

- [Introdução](#introdução)
- [O Que Realmente Acontece por Baixo dos Panos?](#o-que-realmente-acontece-por-baixo-dos-panos)
- [Passo a Passo do Código](#passo-a-passo-do-código)
  - [1. `StreamSerializer` (Baseline com `std::stringstream`)](#1-streamserializer-baseline-com-stdstringstream)
  - [2. `SpanBinarySerializer` (`std::memcpy` com Checagem de Limites)](#2-spanbinaryserializer-stdmemcpy-com-checagem-de-limites)
  - [3. `ZeroCopyPacketView` (Visão `std::span` Alinhada)](#3-zerocopypacketview-visão-stdspan-alinhada)
- [Resultados do Benchmark](#resultados-do-benchmark)
- [Armadilhas Comuns e Quando NÃO Usar](#armadilhas-comuns-e-quando-não-usar)
- [Como Diagnosticar Gargalos de Serialização](#como-diagnosticar-gargalos-de-serialização)
- [Tabela Resumo Comparativa](#tabela-resumo-comparativa)

---

## Introdução

Servidores de jogos e sistemas de replay serializam milhares de snapshots de entidades por tick. Usar `std::ostringstream` / `std::istringstream` é fácil para depurar, mas streams de texto pagam por locks de locale, chamadas virtuais em `streambuf`, conversão decimal para ASCII e realocações no heap.

Quando o registro é **trivialmente copiável** e possui layout fixo (`WireEntitySnapshot`, 32 bytes), ler e gravar bytes diretamente em `std::span<std::byte>` — ou inspecionar buffers alinhados sem cópia com `ZeroCopyPacketView` — elimina alocações e roda **mais de 3.600x mais rápido**.

---

## O Que Realmente Acontece por Baixo dos Panos?

1. **Enquadramento do Pacote:** O buffer começa com um `PacketHeader` de 16 bytes (`magic`, `version`, `reserved`, `count`, `payload_bytes`) seguido por `count * 32` bytes de structs `WireEntitySnapshot`.
2. **Cópia Segura vs. Visão Zero-Copy:** `std::memcpy` para `std::span<WireEntitySnapshot>` funciona em **qualquer** alinhamento sem violar *strict aliasing*. Já `ZeroCopyPacketView` valida `reinterpret_cast<uintptr_t>(payload_ptr) % alignof(WireEntitySnapshot) == 0` e retorna `std::span<const WireEntitySnapshot>` sem copiar nenhum byte de payload.

```mermaid
flowchart LR
    subgraph Buffer["Buffer Pré-Alocado (std::span<std::byte>)"]
        H["PacketHeader (16 B): magic | ver | count | bytes"] --> P0["WireEntitySnapshot[0] (32 B)"]
        P0 --> P1["WireEntitySnapshot[1] (32 B)"]
        P1 --> PN["..."]
    end

    Buffer -->|"Qualquer alinhamento: std::memcpy"| S["SpanBinarySerializer"]
    Buffer -->|"Alinhado: 0-copy"| V["ZeroCopyPacketView"]
```

---

## Passo a Passo do Código

### 1. `StreamSerializer` (Baseline com `std::stringstream`)

Em [zero_copy_serialization.hpp](../include/zero_copy_serialization.hpp), `StreamSerializer` formata cada `float` e `uint32_t` em texto ASCII e faz o parsing na volta (`5.042,477 ms` para 100 frames equivalentes).

### 2. `SpanBinarySerializer` (`std::memcpy` com Checagem de Limites)

Antes de ler ou escrever, `SpanBinarySerializer` verifica `out_buffer.size() >= total_bytes`, confere `header.magic == kPacketMagic` e valida `header.payload_bytes == header.count * sizeof(WireEntitySnapshot)`:

```cpp
std::memcpy(out_buffer.data(), &header, sizeof(PacketHeader));
if (payload_bytes > 0) {
    std::memcpy(out_buffer.data() + sizeof(PacketHeader), records.data(), payload_bytes);
}
```

### 3. `ZeroCopyPacketView` (Visão `std::span` Alinhada)

`ZeroCopyPacketView::view` valida cabeçalho, tamanho e alinhamento antes de expor `std::span<const WireEntitySnapshot>`, rejeitando buffers truncados, corrompidos ou desalinhados com segurança.

---

## Resultados do Benchmark

Medido com `./build/ZeroCopySerialization_benchmark` (`g++ 13.3.0 -std=c++20 -O2`) para 20.000 entidades x 100 frames equivalentes:

| Serializador | Tempo (ms) | Speedup | Checksum |
|---|---:|---:|---:|
| `std::stringstream` (escalado) | 5,042.477 | 1.0x | 19900.0 |
| `SpanBinarySerializer` (`std::memcpy`) | 3.312 | 1,522.5x | 19900.0 |
| `ZeroCopyPacketView` (`std::span`) | **1.382** | **3,649.4x** | 19900.0 |

---

## Armadilhas Comuns e Quando NÃO Usar

- **NUNCA serialize tipos com ponteiros (`std::string`, `std::vector`):** Garanta sempre `static_assert(std::is_trivially_copyable_v<T>)`.
- **Cuidado com endianness:** `memcpy` bruto assume mesma ordem de bytes (little-endian x86/ARM64).
- **Evite casts desalinhados:** Converter `std::byte*` diretamente para `T*` sem verificar `alignof(T)` é Undefined Behavior (detectado pelo UBSan). Use `std::memcpy` quando o alinhamento não for garantido.

---

## Como Diagnosticar Gargalos de Serialização

1. **Execute com UBSan (`-fsanitize=undefined`):** Detecta acessos desalinhados em visões zero-copy imediatamente.
2. **Profile com `perf`:** Procure símbolos `std::num_put` / `std::num_get` / `std::locale` indicando gargalos de streams de texto.

---

## Tabela Resumo Comparativa

| Critério | `std::stringstream` | `SpanBinarySerializer` (`memcpy`) | `ZeroCopyPacketView` (`span`) |
|---|---|---|---|
| Alocações no heap | Crescimento contínuo de string | **0** (buffer do chamador) | **0** (visão in-place) |
| Exigência de alinhamento | Nenhuma | **Nenhuma** (`memcpy` seguro) | `alignof(T)` verificado |
| Tempo (20k x 100 frames) | 5,042.477 ms | 3.312 ms (**1,522.5x**) | **1.382 ms (3,649.4x)** |
| Legível por humanos | Sim | Binário | Binário |
