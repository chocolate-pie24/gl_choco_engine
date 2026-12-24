<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# GLCE Memory Model

## このドキュメントの使い方

このドキュメントは、GLCEの設計方針・設計判断・内部モデルを、人間とAIの双方が参照できる形で保存することを目的としています。

内容は、設計意図を後から復元できることを重視しているため、一般的なプロジェクトドキュメントより詳細かつ冗長に記述されている場合があります。最初から最後まで通読することを必須とはしていません。

GLCEの設計について知りたい場合は、このドキュメントをAIへ読み込ませた上で、知りたい内容を質問したり、必要な範囲を要約させたりする利用方法を推奨します。

このドキュメント自体の作成・更新にもAIを積極的に利用しています。GLCEでは、設計についてAIと議論し、設計判断が追加・変更された際には、その内容を説明するセクションや記述をAIによって生成し、既存ドキュメントへ追記・挿入する運用を行っています。

そのため、異なる時期に追加された複数のセクションが同じ背景や設計原則を別の観点から説明し、内容が部分的に重複する場合があります。この冗長性は、設計変更の経緯や判断理由を失わず、AIが後から設計意図を復元しやすくするため、ある程度意図的に許容しています。

一方で、同じ方針について複数の異なる正本が生まれることや、古い設計と新しい設計が矛盾したまま残ることは避けます。そのため、AIによる横断的なレビューも利用しながら、文書間および文書内の重複、矛盾、古くなった前提、不要になった記述を定期的に見直し、必要に応じて統合・整理します。

このドキュメントはGLCEの現在の設計方針を表しますが、プロジェクトの発展に伴って更新されることがあります。実装経験からより適切なモデルや方針が得られた場合、既存の設計、実装、および文書そのものを大きく変更することがあります。

GLCEではAIを、単なる文章生成手段ではなく、設計議論、設計レビュー、矛盾の探索、既存方針との照合、ドキュメント生成・更新などに広く利用しています。ただし、AIによる提案や生成内容がそのままGLCEの方針になるわけではありません。最終的に採用された内容は、GLCEの目的、制約、実装経験、および設計思想に基づくプロジェクト上の判断です。

このドキュメントに記載されている方針は、一般的なソフトウェア開発に対する普遍的なベストプラクティスを主張するものではありません。GLCEの目的、制約、設計思想に基づいて採用されているプロジェクト固有の方針です。

最終更新: 2026-12-16

## 1. Purpose

本書は、GLCEにおけるCPU-side memory managementとGPU-side logical range managementの全体構造、各Allocatorの責務、ownership、およびvalidation上のtrust boundaryを説明する。

GPU Memoryについては、GLCEが管理する論理Byte RangeとGPU Buffer Resourceとの関係を対象とする。Graphics API / Driver内部の実Memory管理そのものは本書の対象としない。

個別APIの詳細なcontractは各header / sourceを、validationの一般規則は`validation_policy.md`を参照する。設計判断の経緯は`design_decisions.md`に記録する。

---

## 2. Architecture Overview

GLCEのMemory基盤は、単一のMemory Systemではなく、用途とlifetimeの異なるAllocatorを独立したmoduleとして構成する。

現在のdirectory構成は以下とする。

```text
engine/memory/
├── cpu_allocators/
│   ├── general_allocator/
│   ├── subsystem_allocator/
│   └── frame_allocator/
├── gpu_allocators/
│   ├── range_allocator/
│   └── linear_range_allocator/
└── low_level_allocators/
    ├── free_list_allocator/
    └── linear_allocator/
```

`cpu_allocators/`の各Allocatorは、memory lifetime、ownership、accounting等の上位semanticを持つ。`low_level_allocators/`のFree List AllocatorとLinear Allocatorは、callerから渡された実CPU memory poolを管理するallocation mechanismであり、ApplicationやSubsystem等の上位semanticを持たない。

`gpu_allocators/`の各Allocatorは、GPU Buffer等の論理Byte Rangeを管理する。GPU Allocator自身はCPU上で動作し、管理対象のGPU Bufferやその保存内容を所有しない。自身の管理情報を格納するCPU storageはGeneral Allocatorから取得する。

### Allocation mechanismと利用moduleの関係

```text
CPU-side
    General Allocator   ──> Free List Allocator
    Subsystem Allocator ──> Linear Allocator
    Frame Allocator     ──> Linear Allocator

GPU-side
    GPU Buffer Manager        ──> Range Allocator
    Linear GPU Buffer Manager ──> Linear Range Allocator
```

| Module | 管理対象 | Allocation semantics |
|---|---|---|
| General Allocator | CPU汎用memory | individual allocation / free |
| Subsystem Allocator | CPU subsystem-lifetime memory | linear allocation / reset / rollback |
| Frame Allocator | CPU frame-local memory | linear allocation / reset |
| Free List Allocator | caller-owned CPU memory pool | first-fit / split / coalesce |
| Linear Allocator | caller-owned CPU memory pool | bump allocation / reset / rollback |
| Range Allocator | GPU論理Byte Range | first-fit / individual free |
| Linear Range Allocator | GPU論理Byte Range | bump allocation / reset / rollback |

CPU側とGPU側ではallocation strategyに共通性があるが、実Memory PoolとPointerを扱う契約と、論理Offsetを扱う契約は異なる。現在は共通Allocator interfaceやvtableを設けず、それぞれ独立したmoduleとして維持する。

Memory domainはRendererやPlatform等のruntime systemから利用される基盤であり、`engine/systems/`には属さない。GPU AllocatorもRenderer / Graphics APIには依存しない。GPU Buffer ManagerはGPU Bufferのlifecycleと転送を扱うため、Renderer Resource Domainに置く。

---

## 3. General Allocator

General Allocatorは、GLCE process全体で共有するgeneral lifetime向けAllocatorである。

process-wide singletonとして存在し、backing memory poolを所有する。

```text
Raw backing storage
        │
        ▼
General Allocator
        │
        ▼
Free List Allocator
        │
        ▼
general lifetime allocations
```

backing storageの取得方式とcapacityはBuild Configurationによって決定する。

- Desktopではprocess startup時に`malloc()`でpool全体を取得し、process shutdown時に解放する。
- Embeddedではcompile-time固定容量のstatic storageを使用し、General Allocator自身は`malloc()` / `free()`を使用しない。

General Allocator内部ではFree List Allocatorを使用し、individual allocationのallocate / freeを提供する。

また、callerが要求したlogical allocation sizeをmemory tag別にaccountingする。

---

## 4. Subsystem Allocator

Subsystem Allocatorは、ApplicationやEngine subsystem等の長寿命resourceをまとめて管理するためのAllocatorである。

現在の実装では、Subsystem Allocator object自身とそのbacking memory poolをGeneral Allocatorから取得する。

```text
General Allocator
        │
        ├─ Subsystem Allocator object
        │
        └─ Subsystem backing memory pool
                    │
                    ▼
             Subsystem Allocator
                    │
                    ▼
              Linear Allocator
                    │
                    ▼
             subsystem resources
```

Subsystem Allocatorはbacking memory poolのownershipを持ち、そのpool上のphysical allocation mechanismをLinear Allocatorへ委譲する。

individual allocationのfreeは提供しない。

allocation stateをまとめて破棄する場合は`reset`を使用し、過去のallocation stateまで戻す場合はrollback point / rollbackを使用する。

Subsystem Allocatorも、callerが要求したlogical allocation sizeをmemory tag別にaccountingする。

---

## 5. Frame Allocator

Frame Allocatorは、一つのframeの処理中に必要となり、共通のlifetime boundaryで一括破棄できるCPU-side temporary resourceを管理するAllocatorである。

Subsystem Allocatorと同様に、Allocator object自身とbacking memory poolをGeneral Allocatorから取得し、pool上のallocation mechanismをembedded Linear Allocatorへ委譲する。

```text
General Allocator
    ├─ Frame Allocator object
    └─ Frame backing memory pool
            ↓
       Frame Allocator
            └─ Linear Allocator
                   ↓
              frame-local resources
```

Frame Allocatorはglobal singletonではない。これを利用するownerがobjectのlifetimeとreset timingを管理する。

現行実装ではRender PacketがFrame Allocatorを生成・所有し、Render Packetのreset処理でFrame Allocatorをresetする。Frame Allocatorは個別freeを提供せず、現在のpublic APIにはrollback point / rollbackも設けていない。Resetはallocation stateとlogical accountingを初期状態へ戻す操作であり、backing memory poolを解放するものではない。Reset前のallocationは以後利用しない。

Frame Allocatorは自身のmemory tag domainを持ち、callerが要求したlogical allocation sizeを集計する。現行のallocate処理は要求されたpayloadをzero-clearする。従って、下位Linear Allocatorのbump allocation自体の計算量と、Frame Allocatorのallocate全体の計算量は区別する。

現行Static / Dynamic Text Renderingはともに一時Geometry ObjectとVertex ArrayをGeneral Allocatorから取得し、Upload完了後にDestroyする。Dynamic Pointも一時Opaque Geometryと要求時のOptional AABBをGeneral Allocatorから取得し、Mesh生成中に正常破棄する（Scene所有Vertex Arrayは借用）。CPU一時StorageのLifetimeはGPU RangeのLifetimeと異なる。2026-12-19の合意では将来Renderer FrontendがFrame Allocatorを明示的に所有し、Dynamic Geometry生成へborrowさせる方向とする。Global Singleton化はしない。Dynamic Textの導入はGeometry Generator / Storage Ownership / Validator再編と併せて後続Refactoringで再評価する。今回、現行Allocator契約・Render PacketのOwnerは変更しない。

---

## 6. Low-level Allocators

### Free List Allocator

Free List Allocatorは、General Allocatorのphysical allocation mechanismとして使用する。

各blockにmetadataを保持し、allocation / free / split / coalesceを管理する。

このため、現在allocation中のpayload先頭pointerであるか、allocation sizeはいくつか、といったallocation-level informationを判定できる。

### Linear Allocator

Linear Allocatorは、Subsystem AllocatorおよびFrame Allocatorのphysical allocation mechanismとして使用するbump allocatorである。

```text
memory_pool
    │
    ├───────────────┬──────────────────
    │   in use      │      unused
    │               │
    └───────────────┴──────────────────
                    ^
                 head_ptr
```

Linear Allocatorはallocationごとのmetadata、boundary、requested size、identityを保持しない。

そのため、pointerについて判定できるのは、

```text
memory_pool <= ptr < head_ptr
```

というcurrent in-use rangeへのmembershipまでである。

allocation payloadの先頭、特定allocationへの所属、historical allocation identityは保証しない。

両Low-level Allocatorはmemory tagや上位のlifetime policyを持たず、backing memory pool自体も所有しない。

---

## 7. GPU Allocators

### 7.1 Logical RangeとGPU Buffer Storage

GPU Allocatorは、capacityで表される論理領域`[0, capacity)`のByte Rangeを管理する。管理対象の実Memoryを指すPointerは保持する必要がなく、GPU Bufferを生成・破棄したり、データを転送したりする責務も持たない。

```text
GPU Buffer Manager / Linear GPU Buffer Manager
    ├─ owns GPU Allocator
    │      └─ logical capacity / allocation state
    │         CPU storage supplied by General Allocator
    │
    ├─ owns Renderer Backend GPU Buffer
    │      └─ Graphics API / Driver-managed buffer storage
    │
    └─ borrows Renderer Backend Context
```

Managerは同一のcapacityを論理AllocatorとGPU Bufferの生成に使用し、論理RangeとBuffer Storageの関係を成立させる。GPU Allocatorを破棄してもGPU Bufferそのものは解放されず、GPU Bufferの破棄も論理Allocatorの破棄とは別のoperationである。

GPU Allocatorのcapacityは論理領域の大きさであり、General Allocatorから取得するCPU metadataのstorage sizeとは独立している。

### 7.2 Range Allocator

`range_allocator`は、異なるlifetimeを持つRangeのindividual allocation / freeを提供する。

任意の正整数の固定base alignmentを持ち、要求Sizeをalignmentの整数倍へ切り上げた上で、first-fit方式で連続したFREE Rangeを探索する。必要に応じてRangeをsplitし、free時には隣接するFREE Rangeをcoalesceする。

Allocator自身とnode poolのCPU storageをGeneral Allocatorから取得する。Node poolはcreate時に確保し、通常のallocate / freeで新たなCPU-side dynamic allocationを必要としない。個別Allocation数には生成時に設定する上限がある。

成功時には`range_allocation_t`を返す。Descriptorはowner、node index、offset、allocated sizeを持ち、free時の対象Rangeの特定に使用する。Allocation identityを管理するが、解放後に同一のdescriptor情報が再利用された場合のhistorical identityまで保証するものではない。

既存`gpu_buffer_manager`はこのAllocatorを使用する。長寿命Geometry等、個々のRangeが異なる時点で生成・解放される場合に適している。

### 7.3 Linear Range Allocator

`linear_range_allocator`は、共通のlifetime boundaryでまとめて破棄できる論理Rangeを管理するbump allocatorである。主要な内部stateは以下だけである。

```text
capacity     : 管理対象の論理領域の大きさ（生成後不変）
head_offset  : 現在の消費Rangeの終端

0                    head_offset              capacity
├────────────────────────┼────────────────────────┤
│ consumed range         │ unused range           │
```

Allocationごとの`required_align`は任意の正整数とする。Allocation開始Offsetをalignment境界へ切り上げ、要求Sizeを加えた値がcapacity以内であることを確認してHeadを更新する。

```text
aligned_offset = align_up(head_offset, required_align)
new_offset     = aligned_offset + required_size

成功時:
    head_offset = new_offset
    output      = aligned_offset
```

Alignment計算と加算のoverflowを検査する。要求Size自体をalignment単位へ切り上げることは要求せず、開始Offsetまでのpaddingも消費Rangeに含める。従ってHead自体は次回Allocationのalignment境界にあるとは限らない。

Per-allocation metadata、Allocation Identity、個別Allocation数の上限、individual freeは持たない。ResetではHeadを0へ戻す。RollbackではCaller-ownedなOffset Snapshotを使用する。

```c
typedef struct linear_range_allocator_rollback_point {
    size_t offset;
} linear_range_allocator_rollback_point_t;
```

Rollback Pointが現在のHead以下であることを検査し、Headだけを復元する。Capacityは変更しない。同一位置へのRollbackも許容する。

Rollback Pointの取得元AllocatorとGenerationは保持しない。Callerは同一Allocatorから取得した変更されていないPointを使用し、Resetや先行Rollbackによって無効になったPoint、およびRollbackで無効になったRangeを再利用しない。Offsetの大小関係だけでは出所やhistorical livenessを証明できない。

通常のallocate / reset / rollbackにおけるRange管理mechanismはAllocation数に依存しないO(1) operationである。この性質はautomatic diagnostic validationや上位のGPU転送・同期を含めた実行時間の保証ではない。

### 7.4 GPU Buffer ManagerとLinear GPU Buffer Manager

両ManagerはRenderer Resource Domain内の独立moduleであり、既存の`gpu_buffer_manager`を`linear_gpu_buffer_manager`へ置き換えるものではない。Resourceのlifetimeに応じて選択する。

| | GPU Buffer Manager | Linear GPU Buffer Manager |
|---|---|---|
| Allocation mechanism | Range Allocator | Linear Range Allocator |
| Write成功時の出力 | Range Allocation Descriptor | Byte Offset |
| Range解放 | individual free | reset |
| 用途 | 異なるlifetimeのResource | 共通lifetimeのResource |

両GPU Buffer Managerは生成時のConfigとして`gpu_buffer_size`、`base_align`、`buffer_usage`を受け取る。全Writeに同じbase alignmentを適用し、Write Sizeはその整数倍とする。Vertex / Index LayoutとAlignmentの決定、Byte OffsetからDraw Rangeへの変換は上位moduleの責務である。通常Managerは個別Allocation数の上限もConfigで受け取る。

Linear GPU Buffer Managerの`write()`はRollback Point取得、論理Range確保、TRANSFERへのBind、Data Subload、同じTargetからのUnbindを組み合わせる。成功時のみByte OffsetをOutputする。Allocation後のRecoverable Failureでは、Manager内部で論理Allocation状態をRollbackし、必要に応じてTRANSFER Bindingを解除する。以前のBindingを取得・復元するものではない。途中状態や後始末をCallerへ公開・委譲しない。復旧不能なinternal state failureは`DATA_CORRUPTED`として扱い、確定後は`validation_policy.md`のFail-stopに従う。

両ManagerはVBO / EBO共通のStorage管理を提供する。VBO / EBOは別InstanceとしてGPU Buffer・Allocator・Capacity・Alignment・Lifetimeを独立させる。現行UI MeshではVBO用およびEBO用にそれぞれGPU Buffer Manager / Range Allocatorを使用する。その他の既存Non-indexed描画経路は従来通りVBOのみを利用する。TextのStatic / Dynamic Indexed Drawingでは共通の不変EBOを再利用する（TODO-076の基本実装済み）。

Storage操作ではGL33の`GL_COPY_WRITE_BUFFER`を用い、VAO Stateや描画用Bindingを変更しない。描画用TargetとBindingのタイミングはRenderer Frontendが決め、Managerの`bind()` / `unbind()`を通じて実行する。内部GPU Bufferを公開するGetterは設けない。

UI MeshではRender Resource初期化時にVAOをBindした状態でEBOをINDEX TargetへBindし、VAOとの関連付けを確立する。この関連付けはGPU Range AllocationやStorage Transferとは別のoperationであり、VAOがEBOのAllocationやBuffer Objectのlifetime ownerになることを意味しない。関連付け済みのEBOをDrawごとにBindする必要はなく、通常のDraw終了時にEBOをUnbindしない。VAOがBindされた状態でのEBOのUnbindはそのVAOとの関連を解除する。

Rollbackは論理Allocation状態の復元であり、転送済みGPU Dataの復元ではない。Resetも論理Rangeの一括解放であり、GPU Bufferの消去、再生成、実Storage解放、GPU Command完了を意味しない。

Dynamic Point / Text RenderingではFrame単位、Static Point / Text Renderingでは個別ReleaseまでのGPU Range Allocationを採用する。VBO Object自身のlifetimeと、VBO内の各Rangeのlifetimeを区別する。CPU Frame AllocatorのresetはGPU Rangeのresetを自動的に伴わない。

Static TextにはGPU Buffer Manager / Range Allocator、Dynamic TextにはLinear GPU Buffer Manager / Linear Range Allocatorを使用する。現行test_sceneではStatic TextをScene Create時にImportし、Scene Destroy時にReleaseする。各FrameのDynamic Text Import前にFrontend経由でDynamic VBOを一度Resetし、双方をIndexed Drawする。GPU CommandとRange再利用の同期方法・性能測定・包括的検証は後続Work。


### 7.5 GPU Range AllocationとDraw Range

通常のGPU Buffer Managerを利用するGeometry Registry等では、論理Allocation Descriptorと描画用の要素Rangeを対応付けて保持する。Renderer Coreの`draw_range_t`とRenderer Resource Domainの`gpu_buffer_range_t`はそれぞれ次の役割を持つ。

```c
typedef struct draw_range {
    size_t first;
    size_t count;
} draw_range_t;

typedef struct gpu_buffer_range {
    draw_range_t draw_range;
    range_allocation_t allocation_info;
} gpu_buffer_range_t;
```

| Descriptor | 単位 / semantic | 用途 |
|---|---|---|
| `range_allocation_t` | 論理Byte RangeとAllocation Identity | Range Allocatorによる確保・解放 |
| `draw_range_t` | VertexまたはIndexの要素数（first / count） | 描画対象の指定 |
| `gpu_buffer_range_t` | 上記2つの対応 | GeometryのGPU Range管理 |

GPU Buffer ManagerのAllocation / WriteはByte単位で行う。要素LayoutとAlignmentを知る上位のGeometry生成処理等が、成功時のAllocation Offsetを要素Sizeで除算して`draw_range.first`を求め、実際の要素数を`draw_range.count`に設定する。Allocationの解放には`allocation_info`を使用し、Draw RangeからAllocation Descriptorを復元しない。現行Static UI Text Meshは`gpu_buffer_range_t`を直接保持し、Dynamic UI Text Meshは`draw_range_t`だけを保持する。GPU Rangeの利用権は上位Ownerが管理する。両Meshは個別のEBO Allocationを保持しない。

現行UI Mesh Geometry（固定Quad）では次の2つのRangeを独立したManagerから取得する。

| | VBO | EBO |
|---|---|---|
| 要素型 | `ui_vertex_t` | `uint16_t` |
| Write Size | `4 * sizeof(ui_vertex_t)` | `6 * sizeof(uint16_t)` |
| Draw Rangeのfirst | VBO Allocation Offset / Vertex Size | EBO Allocation Offset / Index Size |
| Draw Rangeのcount | 4 | 6 |

EBOに格納するIndexはGeometry-local Indexであり、VBO上の配置に応じたIndex値の書き換えは行わない。GL33ではVertex RangeのfirstをBase Vertexとし、Index RangeのfirstをByte Offsetへ変換してIndexed Drawを行う。

`draw_range_t`はAllocation Identity、Buffer Capacity、Limitを保持しない。Draw Range自体はStorageのownerではなく、個別free、reset、rollbackによって対応するAllocationの利用権が失われた後もDescriptorの値が残り得る。Callerは対象Rangeのlifetime契約に従い、無効化されたDraw Rangeを再利用しない。

---

## 8. Logical Accounting and Physical Usage

General / Subsystem / Frame Allocatorは、callerが要求したallocation sizeをlogical accountingとして保持する。

一方、low-level allocatorが管理するphysical memory usageには、alignment paddingやblock metadata等が含まれる場合がある。

したがって、

```text
logical allocated size
    !=
physical used size
```

となることを許容する。

両者は異なるsemanticを持つため、同一値であることを要求しない。

GPU側でも、要求されたpayload sizeと論理Rangeの消費量は一致するとは限らない。Range Allocatorのallocated sizeにはalignment paddingが含まれ、Linear Range Allocatorのhead_offsetにもAllocation開始位置までのpaddingが含まれ得る。

GPU論理Rangeの消費量、GPU Bufferのcapacity、GPU Allocator自身が使用するCPU metadata size、Graphics API / Driver内部の実Memory使用量は別のsemanticである。これらを同一のaccounting値として扱わない。

2026-12-11にRange / Linear Range Allocatorと対応するGPU Buffer ManagerのStatus取得を整備した。取得値は呼び出し時点の正常な論理管理状態のSnapshotとする。

| Status項目 | Accounting上の意味 |
|---|---|
| Range Allocator allocated size | Alignment Paddingを含む生存ALLOCATED Rangeの合計Byte数 |
| Linear Range Allocator used size | Head Offset。開始位置調整のPaddingを含む消費RangeのByte数 |
| Free size | 論理Capacityから上記の占有量を引いたByte数 |
| Range largest free block size | 最大の連続FREE RangeのByte数 |
| Range max allocatable size | Largest free block sizeをbase alignmentの倍数へ切り下げた値。最大同時Allocation数による制約は考慮せず、Allocation成功の保証ではない |
| Allocation count / max allocation count | Range方式の生存Allocation数 / 同時Allocation数上限。Linear方式にはこの個別Countを持たない |

Range StatusはFREE Rangeの走査を伴うO(n)、Linear StatusはHead OffsetとCapacityから取得するO(1)の情報である。GPU Allocator / ManagerのStatus取得は正常なObjectを前提とし、Canonical Validatorを実行しない。

Renderer FrontendはConfigで指定する描画要素のSemanticに合わせ、Buffer Capacityおよび占有Byte数を1要素当たりのByte数で割り、端数を切り捨ててElement Capacity / Usageを表示する。Lineは2 Vertex、Pointは1 Vertex、UI Geometry / GlyphのVBOは4 Vertex、対応するEBOは6 Index、Untexturedは1 Vertexを単位とする。Element UsageはPaddingを含む占有相当数であり、実際に格納された要素数や描画数、Resource数を保証しない。UI Text Shared EBOはStatic / Dynamic Glyph Capacityの大きい方に対応し、初期化時に共通Index Patternを全容量分生成するため、使用率100%は正常である。

これらは論理Storage Budgetの観測値であり、GPU Driverの実Memory消費量を取得するものではない。表示責務・SnapshotのOwnershipはdesign_decisions.mdの2026-12-11 Decisionを参照する。

---

## 9. Alignment

Alignmentの計算および判定に関する共通整数演算は`engine/base/intmath.h`が提供する。CPU-side Allocatorが扱うAddressと、GPU-side Allocatorが扱う論理Offsetを区別し、それぞれの型およびAlignment契約に適したAPIを使用する。

### CPU-side alignment

CPU-side Allocatorが返すallocationは、原則として`alignof(max_align_t)`へalignmentする。

個別のcallerが任意alignmentを指定するmodelは採用せず、Memory基盤側で共通のalignment contractを持つ。

### GPU-side alignment

Range Allocatorはcreate時に任意の正整数の固定base alignmentを指定し、各Allocationに同じalignmentを要求する。開始Offsetと実確保Sizeはその整数倍となる。

Linear Range AllocatorはAllocationごとに任意の正整数alignmentを指定し、開始Offsetをalignmentする。要求Sizeをalignment単位に切り上げる方式ではない。

両GPU Buffer Managerでは内部Configの任意の正整数のbase alignmentを全Allocationに適用し、Write Sizeをその整数倍に制約する。Linear GPU Buffer Managerでは初期Headが0であるため、正規Writeの連続では追加のalignment paddingを必要としない。

GPU Rangeのalignmentは論理Byte Offsetに対する契約であり、CPU Pointerのalignmentと同一ではない。Application向けVBO / EBO Configは`base_align`を持たず、Renderer FrontendがVertex型の`sizeof()`（Stride）またはIndex型の`sizeof()`を内部Manager Configに設定する。現行UI MeshではVBOに`sizeof(ui_vertex_t)`、EBOに`sizeof(uint16_t)`を設定する。各Managerの成功契約によりAllocation Offsetが対応する要素Sizeの整数倍であることを利用し、Pipelineでは同じAlignmentの再検査を行わない。

GPU API固有の追加制約はRenderer Backend側で扱う。OpenGL API固有の制約とError Handlingの詳細はTODO-007 / TODO-079に、既存GPU Bufferの型変換境界の見直しはTODO-082に残す。

---

## 10. Allocation-level Validation Authority

`engine/memory`は、GLCE内部におけるallocation-level validationのauthorityである。

上位moduleのvalidatorは、対象pointerを管理するMemory moduleが提供するquery結果を信頼してよい。

ただし、Allocatorごとに保持するmetadataとallocation semanticsが異なるため、提供できるvalidation能力も異なる。

```text
General / Free List based allocation
    allocation-level metadataあり
    → live allocationのpayload先頭を判定可能

Subsystem / Frame / Linear based allocation
    per-allocation metadataなし
    → current in-use rangeへのmembershipのみ判定可能
```

上位validatorは、管理Allocatorが提供していないallocation identityを独自に仮定しない。

CPU-side storageのallocation validityと、GPU論理Rangeのvalidityは区別する。Range Allocatorは自身が管理するRangeおよびallocation metadataのauthorityを持つ。Linear Range Allocatorはcapacityとhead_offsetの整合性を管理し、個別Rangeのidentityやhistorical livenessは提供しない。

GPU Allocatorの内部stateがvalidであることは、GPU Bufferの実Storage、GPU Commandの完了、またはそのRangeに格納されたVertex / Index Data等のsemantic validityを保証しない。

`draw_range_is_valid()`による非ゼロCountおよび`first + count`の表現可能性の検査と、実際のGPU論理Allocationのvalidityは区別する。`gpu_buffer_range_is_valid()`は現行実装ではDraw RangeとAllocation DescriptorそれぞれのValidatorを呼び出す。両者の対応関係や、対象Manager / Registry / Geometryとのsemanticな関係のすべてを検証するものではない。UI Mesh Geometry Registryの`registry_entry_is_valid()`にはRegistry・VBO Range・EBO Rangeの相互関係の検証に関するTODOが残っている。これらの横断的なValidation整備はValidation Policy適合の独立Work（旧TODO-025〜028の統合対象）で扱う。

Module自身が確保する独立ObjectのCPU-side allocation方式は、そのModuleの実装詳細として扱う。上位ModuleがChild Object自身のallocation方式を知って直接検査することを前提とせず、対応するChild Validatorへ委譲する。自身が直接管理するraw storageやcaller-provided storageは区別する。検査責務とautomatic validationの実行位置に関する詳細は`validation_policy.md`を正本とする。既存Validatorの横断整備は別Workで扱う。

---

## 11. Memory Validation Trust Boundary

Memory基盤自身のvalidatorは、allocator metadataが完全に無傷であることを別のallocation authorityによって証明するものではない。

各Allocatorは、その管理対象に応じて既知のbacking memory range、論理capacity、physical layout、head position、および局所metadata間の整合性から、検出可能なcorruptionを検査する。

```text
Upper-layer validator
        │
        │ allocation queryを信頼
        ▼
    engine/memory
========================
 allocation-level
 validation trust boundary
========================
        │
        ├─ Free List Allocator metadata
        ├─ Linear Allocator state
        ├─ Range Allocator metadata
        └─ Linear Range Allocator state
```

これはallocator metadataのvalidityを別のAllocatorへ再帰的に問い合わせ続ける構造を避け、GLCE内部でvalidationのtrust boundaryを明確にするためである。

なお、このboundaryはGLCE software architecture内部のものであり、OS、libc、linker、virtual memory、hardware等まで含めて完全性を保証するものではない。

GPU AllocatorがGeneral Allocatorから自身のCPU storageを確保する場合、そのallocation validityにはGeneral Allocatorのqueryを利用できる。これは既存のMemory domain内のstorage authorityを利用するものであり、allocator metadataの完全性を再帰的に証明することを意味しない。

Graphics API / Driverが管理するGPU Bufferの実体は、GLCEのCPU-side allocation queryやGPU論理Rangeのvalidatorが証明できる対象ではない。GPU側のoperation resultと外部resourceの状態はRenderer Backendを介して扱う。GPU Error Handlingの詳細は独立した後続Workとする。

---

## 12. Current Ownership Model

### 12.1 CPU-side storageとlifetime owner

```text
Process / entry
    └─ General Allocator
         ├─ General backing memory pool
         └─ Free List Allocator (mechanism)

Application
    └─ Subsystem Allocator
         ├─ Subsystem backing memory pool
         └─ Linear Allocator (embedded mechanism)

Render Packet
    └─ Frame Allocator
         ├─ Frame backing memory pool
         └─ Linear Allocator (embedded mechanism)
```

General Allocatorはprocess-wideなCPU storage providerである。Subsystem Allocator、Frame Allocator、その他General Allocatorから取得するObjectの利用上のownerは、それらのlifetimeを管理するmoduleであり、General AllocatorがそのObjectのdomain-specific lifecycleを管理することを意味しない。

Subsystem / Frame AllocatorのObjectとbacking memory poolはGeneral Allocatorから取得する。Low-level Allocatorはbacking memory poolを所有しない。Backing memoryのownershipとlifetimeは、それを利用する上位Allocatorが持つ。

### 12.2 GPU-side rangeとbuffer resource

```text
GPU Buffer Manager
    ├─ Range Allocator
    │    └─ range management metadata / node pool
    ├─ Renderer Backend GPU Buffer
    └─ Backend Context (borrow)

Linear GPU Buffer Manager
    ├─ Linear Range Allocator
    │    └─ capacity / head_offset
    ├─ Renderer Backend GPU Buffer
    └─ Backend Context (borrow)
```

Managerは対応するGPU AllocatorとRenderer Backend GPU Bufferを所有する。GPU AllocatorのCPU storageはGeneral Allocatorから取得し、GPU Bufferの実StorageはGraphics API / Driverによって管理される。Backend Contextは上位ownerが保持し、Managerはborrowする。

Allocatorが管理するRangeのlifetimeは、Allocator ObjectやGPU Buffer Object自体のlifetimeとは異なる。Range Allocatorでは個々のRangeを解放し、Linear Range AllocatorではReset / Rollbackで論理Rangeを無効化する。これらのoperationだけでGPU Buffer Objectのlifetimeは終了しない。


現行Renderer FrontendはBackend Context、Line / Static Point / Point Normal / UI / Textured Geometry Resource Manager、Phong Material / Texture Registry、Dynamic Point用Linear GPU Buffer Manager、未移行UI TextのResource Registries・GPU Buffer Managersおよび各Render Resourceを所有する。Render ResourceはShader（ProgramのOwner）とVAOを保持する。Registry / ManagerはRender Resourceから独立したLifetime管理対象である。2026-12-23時点の基本構成は以下の通り。

```text
Renderer Frontend
    ├─ Backend Context
    ├─ Line Geometry Resource Manager
    │    ├─ Line Geometry Registry → Geometry (VBO Range / Optional Local AABB)
    │    └─ GPU Buffer Manager (Line VBO)
    ├─ Static Point Geometry Resource Manager
    │    ├─ Static Point Geometry Registry → Geometry (VBO Range / Optional Local AABB)
    │    └─ GPU Buffer Manager (Static Point VBO)
    ├─ Point Normal Geometry Resource Manager
    │    ├─ Point Normal Geometry Registry → Geometry (VBO Range / Optional Local AABB)
    │    └─ GPU Buffer Manager (Point Normal VBO)
    ├─ Dynamic Point VBO Manager (Linear、直接所有)
    ├─ Phong Material Registry (直接所有)
    │    └─ Entry → Material Value
    ├─ UI Geometry Resource Manager
    │    ├─ UI Geometry Registry → Geometry (VBO / EBO Range)
    │    ├─ GPU Buffer Manager (UI VBO)
    │    └─ GPU Buffer Manager (UI EBO)
    ├─ Textured Geometry Resource Manager
    │    ├─ Textured Geometry Registry → Geometry (VBO / EBO Range / Optional Local AABB)
    │    ├─ GPU Buffer Manager (Textured VBO)
    │    └─ GPU Buffer Manager (Textured EBO)
    ├─ Texture Registry (直接所有)
    │    └─ Entry → Texture Resource
    ├─ Resource Registries (未移行UI Text)
    │    └─ Font Registry
    ├─ GPU Buffer Managers (未移行UI Text)
    │    └─ Static / Dynamic UI Text VBO / Shared EBO
    ├─ Point Mesh Render Resource → 共有Shader / 独立Static・Dynamic VAO
    └─ その他Render Resource → Shader / VAO
```

移行済みのLine / Static Point / Point Normal Geometryは、Geometry Resource Managerが対応RegistryとVBO Managerを直接所有する。RegistryがResource Name、Reference Count、Geometry Objectを所有・管理し、Geometry ObjectがVBO Rangeと生成要求に応じたOptional Local AABBを管理する。CPU Vertex Arrayは永続所有しない。GPU Buffer Object / Range AllocatorはVBO Managerの所有対象であり、GeometryがBuffer Objectを所有するわけではない。Geometryの最終Release時にはRegistryを通じて対応ManagerのRangeを解放し、Geometry Objectおよび所有するOptional Boundsを破棄する。Registry終了はVBO ManagerのLifetime内に行う。

Dynamic PointはRegistry・Geometry ID・専用Resource Managerを持たない。FrontendがVBO Managerを直接所有し、`dynamic_point_geometry_create_from_vertices` はそれをborrowしてWriteする。CPU GeometryはVertex Count / Byte OffsetとOptional AABBを保持するOpaque型で、General Allocatorから取得する。Sceneが保持するVertex Arrayを借用し永続所有しない。Mesh生成APIはGeometryから頂点単位のDraw Range、要求時のAABB値を取得し、CPU Geometryを正常破棄した後に出力する。Mesh ValueはDraw Rangeのみを保持し、CPU Geometryの所有権をSceneへ移さない。GPU Rangeの有効期間は次回Resetまでで、CPU ObjectのDestroyではGPU Rangeを解放しない。SceneがAABBの値や可視化用の独立Line Meshを必要に応じて管理する。Frame Resetは現行test_sceneの直接Draw経路で一度行う。Render Packet / Begin Frameへの統合は後続。

Static / Dynamic Point GeometryのOptional AABBは当面個別Allocation。将来はOpaque性を維持したまま内部を `bool has_local_aabb` と `aabb_3d_t local_aabb` の値保持へ変更する。Frame Allocator移行は§5に記録し、今回の正常解放・Fail-stop契約は変更しない。

Point Normal GeometryのFILE ImportではFrontendがLoader出力のCPU Vertex Dataを一時所有し、完成済みDataをManagerに渡す。VERTICES ImportではCallerが保持する配列を借用する。Import ConfigはCallerが所有し、Resource Name / File Pathのコピーを保持するが、借用Vertex Arrayを解放しない。Phong Material Import ConfigはMaterial Valueをコピーして保持する。成功した登録ではRegistryがそれぞれのResourceを独立して所有する。Mesh ValueはGeometry ID / Material IDを保持し、各Resourceの利用権をCallerが管理する。Mesh自身のRegistryやBacking Storageの所有を追加しない。登録済みResourceは名前によりAcquireし、回復可能な部分取得失敗では今回取得した利用権だけを返却する。DATA_CORRUPTED確定後は通常Cleanupを行わない。

現行UI MeshではUI Geometry Resource ManagerがUI Geometry RegistryとVBO / EBO Managerを直接所有する。RegistryはName / Reference Count / Geometryを所有し、GeometryがVBO / EBO両Allocation DescriptorとDraw Rangeを保持する。固定Quadは4 Vertex / 6 U16 Local IndexでAABBを保持しない。GPU Buffer / Range AllocatorのOwnerは対応するManager。Texture RegistryはFrontend直接所有である。

```text
Renderer Frontend (UI Mesh関連のみ抜粋)
    ├─ UI Geometry Resource Manager
    │    ├─ UI Geometry Registry
    │    │    └─ Registry Entry
    │    │         ├─ Resource Name / Reference Count
    │    │         └─ UI Geometry
    │    │              ├─ VBO Range (allocation_info / draw_range)
    │    │              └─ EBO Range (allocation_info / draw_range)
    │    ├─ GPU Buffer Manager (VBO)
    │    │    ├─ Range Allocator
    │    │    └─ GPU Buffer
    │    └─ GPU Buffer Manager (EBO)
    │         ├─ Range Allocator
    │         └─ GPU Buffer
    ├─ Texture Registry → Entry → Texture Resource
    └─ UI Mesh Render Resource
         ├─ Shader (ProgramのOwner)
         └─ VAO (VBO attribute / EBO association)
```

UI Geometryは完成済みVertex / Index配列をborrowしてUploadする。Geometry ObjectはGeneral Allocatorから取得するが、CPU Vertex / Index Arrayを永続保持しない。FILE ImportではUI Mesh Resource OperationがLoader出力のQuad Dataを一時的に用い、VERTICES ImportではCallerのIndexed Dataをborrowする。Import Config自身はCallerが所有し、Name / File Pathのコピーを所有するが、借用したVertex / Index配列は解放しない。Texture ConfigのRGB値は値保持する。ConfigはMeshやRegistryに永続保存しない。

Mesh Resource OperationはStatelessであり、Geometry / Textureの名前を使い既存登録をAcquire、未登録なら生成・登録する（import_or_acquire）。Registry Register成功時にGeometry / Texture ResourceのOwnershipを取得する。Mesh ValueはGeometry ID / Texture IDのみを保持し、Callerが各Resourceの利用権を管理する。両Right取得成功後にMeshを出力し、回復可能な失敗時は取得済みRightを返す。最終Geometry ReleaseではGeometry Destroyが両RangeをManagerへ返す。Registry Deinitializeは両Buffer ManagerのDestroy前に行う。DATA_CORRUPTED確定後は通常Cleanupを続けない。RangeのfreeはGPU Buffer Objectの破棄とは別である。

Textured Geometryの基本実装（2026-12-23）では、専用Resource ManagerがRegistry / VBO / EBO Managerを所有する。Registry EntryはResource Name / Reference Count / Geometryを所有し、GeometryはVBO / EBOのAllocation DescriptorとDraw Rangeおよび要求時のOptional Local AABBを保持する。Geometry ObjectとOptional AABBはGeneral Allocatorから取得し、Vertex / U32 Local Index配列をborrowしてUploadする。CPU配列を永続所有しない。最終ReleaseではGeometryが両RangeをManagerに返し、Registry終了後に両GPU Buffer Managerを破棄する。Manager / RegistryのSubsystem Allocatorによる管理と、独立したGPU Buffer Manager等の正常破棄・Rollbackを区別する。

Textured Geometry Import ConfigはNameをコピー所有し、CallerのVertex / Index配列をborrowしてAABB生成要求を伝える。現時点はVertex入力のみ。ConfigはCallerが破棄し、Mesh / Registryに永続保持しない。Textured Mesh ValueはGeometry ID / Phong Material ID / Diffuse・Specular・Normal Texture IDを保持する。2026-12-24時点では5 IDすべてに対応するResource RightをMesh Resource Operationで取得する。Geometry / Phong Material / Diffuse / Specular / Normalの取得が完了してからMesh Valueを出力し、回復可能な途中失敗では取得済みRightを返す。Releaseは各IDの存在確認後に対応Ownerを通じて各Rightを返す。通常Textureは同一IDを複数Mapで取得した場合も取得ごとにReleaseし、Builtinは固定Reference Countを維持する。Texture Registryは既存Frontend直接所有・他Meshとの共用を維持し、Mesh自身のRegistryは設けない。3 MapそれぞれのConfig / Resource Nameが必要であり、明示的なBuiltin指定は可能だが、省略を自動でDefaultへ解決するAPIは未実装。DATA_CORRUPTED確定後は通常Cleanupを続けない。

Render PacketのTextured Mesh追加は既存Frame Allocator所有・Reset契約に従う。Mesh ValueをPacketのStorageへコピーするが、新たなResource Rightは発生しない。CallerはDraw完了までGeometry / Phong Material / 3 Textureの利用権を維持する。Packet ResetはCPU側Storageの論理Lifetimeを終えるが、Mesh ReleaseやGPU Buffer Rangeの解放ではない。種別別のPacket Storage / APIの共通化は後続TODO-084で検討し、現行所有契約を変更しない。

上記は現行の正常経路とRollbackの設計を示す。全Failure Pathの検証完了やValidation Policyへの全面適合を意味しない。

現行UI Text Meshについても、Font Registryと各GPU Buffer ManagerはRenderer Frontendが所有する。Static / Dynamicの描画経路はShader Program、Font Registryおよび初期化後不変のShared EBOを共用する。VAOはそれぞれ対応するVBOと共通EBOに関連付ける。

```text
Renderer Frontend (UI Text Mesh関連のみ抜粋)
    ├─ GPU Buffer Managers
    │    ├─ GPU Buffer Manager (Static VBO / Range Allocator)
    │    ├─ Linear GPU Buffer Manager (Dynamic VBO / Linear Range Allocator)
    │    └─ Linear GPU Buffer Manager (Shared EBO / 初期化後不変)
    ├─ Resource Registries
    │    └─ Font Registry
    └─ UI Text Mesh Render Resource
         ├─ Static VAO / Dynamic VAO（共通EBOを関連付け）
         └─ Shader Program（共有）
```

Static MeshのAllocation DescriptorとDraw RangeはMesh Valueにあり、Scene等が個別Releaseまでの利用Lifetimeを管理する。Dynamic MeshはDraw Rangeだけを保持し、SceneからFrontend APIを経由してDynamic VBOだけをText生成前にResetする。Release / Reset後もValueは残るが使用しない。Font利用権は別途上位が保持し、Mesh Release後にFont Releaseする。CPU一時Geometryは両経路ともGeneral Allocatorで取得・Upload後Destroyする。Shared EBOのResetやMesh単位のEBO Allocationは行わない。GPU Rangeの論理LifetimeとGPU Command完了は別であり、Reset Authorityの全体設計・GPU同期の詳細は後続で再評価する。

### 12.3 Renderer FrontendのResource LifetimeとConfig

Frontendの生成順序はBackend Context → Line / Static Point / Point Normal / UI / Textured Geometry Resource Managers → Phong Material Registry → Texture Registry → Dynamic Point VBO Manager → UI TextのGPU Buffer Managers → Render Resources → Resource Registries（Font Registry）。終了時は依存順序を維持する（Font Registry → Render Resources → Dynamic PointおよびUI TextのGPU Buffer Managers → Texture / Phong Material Registry → Geometry Resource Managers → Backend）。独立Objectの終了順は厳密な逆順を要求しない。各Geometry Resource ManagerはRegistryを閉じてRangeを解放してから対応VBO / EBO Managerを破棄する。VAOは対応Buffer Objectの破棄前に終了し、共有Point / UI Text Shaderは各一度だけ破棄する。ManagerやTexture ResourceがborrowするBackend Contextはそれらの終了まで生存させる。

Registry / Geometry Resource Manager生成時のCPU-side subsystem allocationは適切なSubsystem Allocator Rollbackで処理する。一方、GPU Buffer ManagerおよびResource Manager生成途中のRecoverable Failureでは、生成済みの独立Resourceを各OwnerのDestroy / Deinitialize契約に従って終了する。Subsystem AllocatorのRollbackだけでは独立したGPU ResourceやManager内部のResourceは解放されない。生成完了後の上位処理の失敗はFrontendのRollbackで処理する。DATA_CORRUPTED確定後は通常のRollbackを行わない。

Application向け`renderer_frontend_config_t`は`renderer_registry_config_t`と`renderer_gpu_buffer_config_t`から構成する。GPU Buffer ConfigではLine、Point、UI Quad、Untextured Vertex、Textured Vertex / Index、Glyph等の論理Capacityと、通常Managerの最大個別Allocation数を明示する。Frontendは要素Layoutに基づきByte Sizeをoverflow検査付きで算出し、AlignmentとBuffer Usageを内部Manager Configに設定する。UI TextのShared EBOはStatic / Dynamic Glyph Capacityの大きい方に対応するIndex容量を持つ。Registry CapacityとGPU Bufferの最大Allocation数は独立した設定値とする。

2026-12-10以降の既存9 GPU Buffer ManagerのInstance構成とStatic / Dynamicの区分を維持し、2026-12-23にTextured専用VBO / EBO Managerを2 Instance追加した（計11）。TexturedはGeometry数、Vertex数、Index数、最大Allocation数を独立指定し、VBOはVertex容量×sizeof(textured_vertex_t)、EBOはIndex容量×sizeof(uint32_t)をChecked Arithmeticで算出し、各要素サイズをAlignmentに使用する。B-08.A / B / C / Dで5 Managerの直接OwnerをGeometry Resource Managerへ移管した（Line / Point Normal / Static PointそれぞれVBO 1、UI VBO / EBO 2）。Dynamic Point VBO ManagerはFrontend直接Field、従来9 Instanceのうち残る3 ManagerはUI Textの集約構造で所有する。Resource Registries集約構造はFont Registryのみ。既存UI TextのShared EBO以外の共有化は行わない。GPU Buffer Status取得APIとApplication表示は2026-12-11に実装したが、移行済みLine / Static Point / Untextured / Dynamic Point / UIの表示用Snapshot再接続は保留。UI VBO / EBO Status Getterは実装済み。正常ObjectのStatus取得と表示用への変換を分離する案をB-08.Eに残す。Accountingの意味は§8を参照。新Config / Byte容量指定・Render Resource廃止の全面移行は延期し、現実装のConfig契約を維持する。

### 12.4 Texture / Font ResourceのCPU・GPU Lifetime（2026-12-24更新）

```text
UI / Textured Mesh Resource Operations: texture_import_or_acquire (通常Resource取得中のみ)
    ├─ Temporary CPU Pixel Data (General Allocator)
    └─ Unregistered Texture Resource (登録成功まで)

Builtin Asset (static const uint8_t Pixel Data, non-owned)
    └─ Borrow during Registry Create / GPU Upload

Texture Registry (Frontend-owned)
    ├─ Reserved Builtin Entries (5 fixed IDs; Reference Count = 1)
    │    ├─ Resource Name (owned)
    │    └─ Texture Resource (owned)
    │         ├─ Backend Texture (owned)
    │         └─ Backend Context (borrow)
    └─ Regular Registered Entry
         ├─ Resource Name
         ├─ Reference Count (normal Acquire / Release)
         └─ Texture Resource
              ├─ Backend Texture (owned)
              └─ Backend Context (borrow)

Font Registry
    └─ Registered Entry
         ├─ Font Atlas Asset (borrow; 現行はstatic const)
         ├─ Reference Count
         └─ Texture Resource (owned)
              ├─ Backend Texture (owned)
              └─ Backend Context (borrow)
```

Texture RegistryはRenderer Frontendが直接所有し、Texture Pipeline / 専用Texture Resource Managerは設けない。UI / Textured Mesh Resource Operationの各private helperは既存名をAcquireし、未登録の場合のみBMP Loader（UIは任意Solid Color生成にも対応）→ Texture Resource Create → Registry Registerを行う。Textured MeshはFILE / BUILTINを使用し、Builtinは固定IDの既登録Resourceを利用する。CPU Pixel DataをCreateにborrowし、Upload後にBMP Loader固有のPixel DestroyまたはGeneral Allocator Free（TEXTURE Tag）で解放する。RegistryはCPU Pixel Dataを保存せず、登録成功時にTexture ResourceのOwnershipを取得する。通常ResourceのみAcquireでReference Count増加、最終Releaseで破棄する。回復可能な失敗では一時Data・未登録Resourceを取得側が解放し、DATA_CORRUPTED確定後は通常Cleanupを行わない。

BuiltinはStatic constのRGB8 Pixel Data（5 Asset）を `texture_registry_create()` 内からborrowしてUploadする。Asset Data自体をAllocatorで確保・Copy・Move・Freeしない。Registryのprivate helperがGPU Texture Resource・Nameを一時所有し5種生成完了後に固定SlotへCommitする。回復可能な構築失敗時は未Commit Resource・Nameを解放し、RegistryのSubsystem AllocatorをRollbackする。登録後のName / Texture ResourceのOwnerはRegistry。通常容量に5 Slot加算、Entry型は共通。Builtin Reference Countは固定1とし、Acquire / Releaseでは増減・破棄しない。Registry Deinitialize時に通常Entryと共に所有Resourceを解放し、Backend ContextはResourceの終了まで生存させる。固定ID・Nameの詳細は2026-12-22のDesign Decisionを参照。Solid Color生成経路は任意色用途として維持する。

Texture ResourceはGeneral Allocatorから取得する独立Objectであり、Backend Textureを所有する。Backend Textureのallocation方式とGPU Storageの管理はBackend concreteの責務である。Backend Contextはborrowし、Texture Resourceの終了まで生存させる。Root Allocation Validityは各Object自身のModuleのValidatorが検査し、ParentはChild Validatorへ委譲する（§10およびvalidation_policy.md参照）。GPU StorageはGraphics API / Driver側の管理対象である。

Font RegistryはTexture Registryと独立し、Font Atlas AssetのPointer IdentityとReference Countに基づきTexture Resourceを所有する。Atlas / Glyph DataはFont用途の静的Assetであり、通常Texture取得経路の一時Pixel Dataと異なり解放しない。AtlasのLifetimeはCaller Contractに従う。

Upload時のUnit 0は一時的な操作値であり、Texture ResourceのLifetime・Identity・Ownershipに含まれない。Draw時のUnitはRenderer Frontendが用途に応じて指定する。Textured MeshはDiffuse = 0 / Normal = 1 / Specular = 2を設定・Bindし、Sampler Uniformとの対応を維持する。Unit自体はResource Rightではない。同じBuiltin White IDはDiffuse / Specular用途に共用可能。Builtin Textureの静的Asset / 常駐Registry Entryは実装済み。

本節はB-01 / B-02、B-08.DおよびB-03〜B-06の実装結果を示す。Line / Point Normal / Static Point / UIは§12.2のOwnershipへ移行済み。Dynamic PointもFrontend直接VBO所有・CPU一時Geometryへ移行済み。残るUI Text / Fontの管理責務・Font Pipelineの存廃は今後個別設計する。Frontend DomainのStateless Moduleは移行済みSliceで実装済みだが、Render Packet拡張 / Frame Lifecycle（B-08.F）は未実装。現行Scene側Reset契約を維持する。

2026-12-16の§12.2 / §12.3更新は `glce_source_context(20261216-053148).txt` の所有構造・生成 / 終了処理と開発者の動作報告に基づく。全Failure Path、全Build Mode / 全Sceneの検証完了を意味しない。

2026-12-19の更新: 最新照合Sourceは `glce_source_context(20261219-050206).txt`。開発者からStatic / Dynamic Pointの基本描画成功報告がある。Source Contextの対象Moduleを静的に照合したが、追加Build / GPU実行、全Build Mode、全Scene回帰、AABB出力経路、容量境界・Failure Injection、終了時解放、最終Commit / Merge結果、ゴミ掃除後のSourceは未確認。

2026-12-21の更新: 最新照合Sourceは `glce_source_context(20261220-235812).txt`。開発者からUI Meshを含む描画成功報告がある。関連Sourceの静的照合に基づく更新であり、今回の文書更新では追加Build / GPU実行・Failure Injection・Commit / Mergeを行っていない。全Build ModeのClean Build / Link、全Scene回帰、Range / Reference Countの詳細検証、終了時解放および最終Commit結果は未確認。

2026-12-22の§12.4更新は `glce_source_context(20261222-040124).txt` のBuiltin Asset / Texture Registry Create / Acquire / Release / UI取得経路の静的照合と開発者による基本描画成功報告に基づく。全Failure Path・Lifecycleの実測確認は未実施。2026-12-23のTextured Mesh基本実装は§12.2 / §12.3に反映した。当時はTexture Right取得・BindingとCube実描画が未完了だった。最終5 ID構成には§12.4の通常 / Builtin Lifetimeを適用する方針とした。

2026-12-24の更新: `glce_source_context(20261223-222002).txt` のTextured Mesh Resource Operation / Renderer / Shader / test_sceneを照合し、5 IDの取得・Release・Rollback、共有Texture Registry、3 Sampler Bindingを§12.2 / §12.4に反映した。開発者によるBuild・回転Cube描画・各Mapの視覚効果確認報告がある。今回の文書更新自体では追加Build / GPU実行・全Failure Path / Reference Count / 終了時包括検証・実際のCommit / Merge結果確認を行っていない。残検証はTODO-014、Map省略Interface・横断ArchitectureはTODO-084へ引き継ぐ。
