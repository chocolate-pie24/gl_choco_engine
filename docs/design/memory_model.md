<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# GLCE Memory Model

最終更新: 2026-12-28

## 1. Purpose

本書は、GLCEのMemory domainにおける現在の設計モデルを説明する。

対象は以下とする。

- CPU-side memory managementとGPU-side logical range managementの全体構造
- Backing Storageの取得元、ownership、lifetime
- Memory Configurationの意味と設定方針
- 各Allocatorの責務、allocation mechanism、GLCE内での用途
- Memory Accounting、Alignment、Allocation-level Validation Authority

GPU Memoryについては、GLCEが管理する論理Byte RangeとGPU Buffer Resourceとの関係を対象とする。Graphics API / Driver内部の実Memory管理は対象としない。

Memory domainに関する現在の設計方針を本書で管理する。個別APIの仕様・実装は各header / sourceを、共通のValidation Policyは[validation_policy.md](validation_policy.md)、Boundary Modelは[boundary_model.md](boundary_model.md)、設計判断の経緯は[design_decisions.md](design_decisions.md)を参照する。

---

## 2. Architecture Overview

GLCEのMemory基盤は、用途とlifetimeの異なるAllocatorを独立したmoduleとして構成する。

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

| Allocator分類 | 責務 |
|---|---|
| CPU Allocators | CPU-side allocationのlifetime、ownership、accounting等の上位semanticを管理する |
| Low-level Allocators | Callerから渡されたCPU memory pool上のallocation mechanismを提供する |
| GPU Allocators | GPU Buffer等に対応する論理Byte Rangeのallocation stateを管理する |

Memory domainはPlatform、Renderer等から利用される基盤であり、特定のSubsystemに属さない。

CPU Pointerと実Memory Poolを扱うAllocatorと、論理Byte Offsetを扱うAllocatorではcontractが異なるため、これらを共通Allocator interfaceやvtableによって統一しない。

### 2.1 CPU Allocatorの役割と選択理由

CPU-side Memoryに対しては、General Allocator、Subsystem Allocator、Frame Allocatorの3種類のHigh-level Allocatorを設ける。

General Allocatorだけでも、個々のAllocationを管理して必要な時点でFreeすることで、GLCEのCPU-side Storageを確保することは可能である。しかし、すべてのAllocationを個別に管理する必要があるわけではない。共通のLifetimeを持つAllocationについては、個別の解放管理やPer-allocation Metadataを省き、一括して管理できる方が、Lifetimeに関する実装を単純に保てる。

| High-level Allocator | Allocation Mechanismと特徴 | 専用Allocatorを設ける理由 | GLCE内での主な用途 |
|---|---|---|---|
| General Allocator | Free List Allocatorによる個別Allocation / Free | 異なるLifetimeを持つStorageを任意の時点で個別に生成・解放するため | Lifetimeが独立したResourceのStorage |
| Subsystem Allocator | Linear Allocatorによる長寿命StorageのAllocation / Reset / Rollback | Subsystemと共通のLifetimeを持つStorageを個別Freeする必要がなく、初期化時の複数Allocationをまとめて管理できるため | Subsystem-lifetime Storage |
| Frame Allocator | Linear Allocatorによる短寿命StorageのAllocation / Reset | 毎Frame生成する一時Storageについて、個別のFreeとPer-allocation Metadataの管理を不要にして、共通のLifetime Boundaryで再利用するため | Render Packet等のFrame-local Storage |

Subsystem AllocatorとFrame Allocatorは同じLow-level Allocation Mechanismを使用するが、想定するLifetime、Reset Timing、Accounting等の上位Semanticが異なるため、独立したHigh-level Allocatorとして構成する。

Allocatorは利用対象の名前ではなく、そのAllocationに要求されるLifetimeと解放単位に基づいて選択する。各Allocatorの詳細は第4〜7章を参照する。

#### Memory Tag

General Allocator、Subsystem Allocator、Frame Allocatorは、それぞれ自身の用途に応じたMemory Tag Domainを持つ。

Memory Tagは、個々のAllocationを用途別に分類し、現在生存するAllocationが要求したMemoryの総量を把握するために使用する。Callerが要求したAllocation SizeをLogical AccountingとしてTag別に集計することで、Memory消費量の観測や容量設定の見直しに利用できる。TagはMemory Poolを分割するものではなく、AllocationのOwnershipやLifetimeを決定するものでもない。

### 2.2 CPU Memory Architecture

![CPU Memory Architecture](images/cpu_memory_architecture.png)

General Allocatorが所有するGeneral Memory Poolを、GLCEのCPU-side allocation基盤とする。

このPoolの取得方式はBuild Configurationによって決定する。

- Desktopでは、Process Startup時にOS / libcの動的StorageからPool全体を取得し、Process Shutdown時に解放する。
- Embeddedでは、Compile-time固定容量のStatic StorageをPoolとして使用する。

Subsystem AllocatorおよびFrame Allocatorは、自身のAllocator ObjectとBacking Memory PoolをGeneral Allocatorから取得する。これらのPoolは別のOS Heapや独立したStatic Storageから取得するものではない。

High-level AllocatorはBacking Memory Poolのownerであり、Low-level AllocatorはHigh-level Allocatorから渡されたPoolを管理するmechanismである。Low-level Allocator自身はPoolの取得・解放を担当しない。

General AllocatorはProcess-wideなStorage Providerであり、そこから取得された各ObjectのDomain-specific Lifetimeまで管理するものではない。各Objectを利用するmoduleが、そのObjectの生成・破棄等の責務を持つ。

従って、Subsystem AllocatorやFrame AllocatorのLifetime中、それらのStorage ProviderであるGeneral Allocatorは利用可能でなければならない。

### 2.3 GPU Memoryの管理方針

GLCEではGeometryごとに個別のVBOを生成する方式ではなく、ShaderやVertex Layout、AllocationのLifetimeに応じた描画経路を単位として、複数のGeometryが利用する固定容量のVBOを構築する。Indexed Drawingで使用するEBOにも同様のRange管理を適用する。

これは、個々のGeometryに対してGPU Buffer Objectを生成・破棄する管理方式ではなく、予め設定したGPU Storage Budgetの中で複数のGeometryが利用する領域を管理する方式である。同一のShader Programを使用する場合でも、Static / Dynamic等のAllocation Lifetimeが異なれば、独立したVBOを使用する。

固定容量を採用する目的は、Buffer生成時に確保するStorageの容量を確定させ、実行中のBufferの動的拡張を必要としないMemory Architectureとすることである。各Bufferの最大容量と全体のBuffer Storage Budgetを事前に計画できるため、利用可能なMemory容量に制約のあるEmbedded環境に適している。CPU-sideのGeneral Memory Poolを固定容量とする設計と同じ思想に基づくが、General Memory Poolの容量はBuild-time、各GPU Bufferの容量はManager生成時に確定する。

VBOの容量が固定され、複数のGeometryが同じBufferを利用するため、Buffer内のどのByte Rangeが使用中であるか、次にどのRangeを割り当てられるかを管理する必要がある。特に個別のLifetimeを持つGeometryについては、他のGeometryの領域と干渉せずに対応するRangeを確保・返却できなければならない。

この論理Byte Rangeを管理するためにGPU Allocatorを設ける。GPU Allocator自体はGPU Buffer Objectの生成・破棄やData転送を行わず、論理領域のAllocation Stateを管理する。

GPU Buffer ManagerとLinear GPU Buffer ManagerはRenderer Resource Domainに属する上位管理moduleであり、GPU Allocatorを利用して、論理Rangeの管理と実際のGPU Buffer ResourceのLifetime・Storage操作を対応付ける。

| 上位管理module | GPU Allocation Mechanism | Lifetimeと主な用途 |
|---|---|---|
| GPU Buffer Manager | Range Allocator（First-fit / Split / Coalesce） | Geometryごとに異なるLifetimeを持つStatic GeometryやStatic Text等のRangeを個別に確保・解放する |
| Linear GPU Buffer Manager | Linear Range Allocator（Bump Allocation） | Dynamic Point / Dynamic Text等の共通Lifetimeを持つRangeをまとめて無効化する。また、個別解放を必要としない不変Bufferの初期化にも使用する |

個別Freeが必要な場合にはRange Allocatorを使用する。一方、すべてのRangeを共通のLifetime Boundaryで無効化できる場合には、個別のAllocation DescriptorやRange List / Node Poolを管理する必要がないため、Linear Range Allocatorを使用する。

GPU Allocatorの詳細は第8章を参照する。

### 2.4 GPU Memory Architecture

![GPU Memory Architecture](images/gpu_memory_architecture.png)

GPU AllocatorはCPU上で動作し、General Allocatorから自身のObjectおよび必要な管理情報用Storageを取得する。

GPU Allocatorが管理する論理領域は実MemoryへのPointerを必要としない。GPU Bufferの生成・破棄・データ転送はGPU Allocatorの責務ではない。

GPU Buffer Managerが、対応するGPU AllocatorとRenderer Backend GPU Bufferを所有して、同じByte Capacityの論理領域とBuffer Storageを対応付ける。

GPU Buffer自体のStorageはGraphics API / Driverによって管理される。GPU AllocatorのCPU-side Storageと、GPU BufferのCapacityはそれぞれ独立したMemory Budgetである。

GPU AllocatorはRendererやGraphics APIに依存しない。一方、GPU Buffer ManagerはGPU ResourceのLifetimeと転送を扱うためRenderer Resource Domainに属する。

---

## 3. Memory Configuration

### 3.1 設定の分類

Memoryに関する設定は、Binary全体で固定されるBuild Configurationと、実行時に生成する各Allocator / ResourceのMemory Budgetを指定するConfigurationに区別する。

| 設定対象 | 設定するタイミング | 意味 |
|---|---|---|
| General AllocatorのMemory Policy | Build-time | General Memory Poolの取得方式 |
| General Memory Pool Size | Build-time | GLCEのGeneral Allocatorが管理するCPU Memoryの総容量 |
| Subsystem Memory Pool Size | Subsystem Allocator生成時 | Subsystem-lifetime allocation用のByte Capacity |
| Frame Memory Pool Size | Frame Allocator生成時 | Frame-local allocation用のByte Capacity |
| GPU Buffer Capacity | GPU Allocator / Buffer Manager生成時 | 論理Byte RangeおよびGPU Bufferの総容量 |
| 最大同時Allocation数 | Range Allocator / GPU Buffer Manager生成時 | 同時に管理する個別RangeとCPU-side Node Poolの規模 |
| GPU Range Alignment | Allocator生成時またはAllocation時 | 各論理Rangeの配置境界 |

固定値の選択そのものと、その設定値が表すSemanticを区別する。現在設定されている具体的な容量・個数は各ConfigurationのSourceを正本とし、本書には重複して保持しない。

### 3.2 Build-time Memory Configuration

GLCE全体のBuild Configurationは、`glce/config/build_config.h`を唯一の設定元とする。

Memory domainに関係する項目は以下である。

| 設定 | 意味 |
|---|---|
| `GLCE_BUILD_MEMORY_POLICY_DESKTOP` | General Memory Pool全体をProcess Startup時に`malloc()`で取得し、Shutdown時に`free()`で解放する |
| `GLCE_BUILD_MEMORY_POLICY_EMBEDDED` | Compile-time固定容量のStatic StorageをGeneral Memory Poolとして使用する。General Allocator自身は`malloc()` / `free()`を使用しない |
| `GLCE_BUILD_MEMORY_POOL_SIZE` | General Memory Poolの総Byte Capacity。正の値を指定する |

Memory Policyはどちらか一方のみを選択する。未選択、複数選択、不正なPool SizeはCompile-time Errorとして扱う。

Desktop / EmbeddedはGLCE全体のBuild Profileを意味するものではなく、General Memory PoolのBacking Storage Policyを表す。

各CPU Allocatorおよびその利用moduleは、General Allocatorより下位のStorage Policyに依存せず、同じAllocatorのcontractに基づいて動作できる。

General Memory Pool SizeをBuild-timeに固定する目的は、GLCEが自前のAllocator群を通じて管理するCPU-side allocation領域の上限を明確にし、Embeddedでも容量が確定したStorage上に同じMemory Architectureを構築できるようにすることである。DesktopでもGeneral Memory Poolの容量は固定され、必要に応じてOS HeapからPoolを拡張するmodelは採用しない。

Build ConfigurationはBinary全体で固定されるcontractであり、Command-line overrideやRuntime selectionを行う設定値ではない。現在の少数の設定項目のために外部Configuration FileやGeneratorを持つよりも、C Headerで直接定義し、Compile-timeに検査できる構造を優先する。

### 3.3 CPU-side Pool Size

Subsystem AllocatorとFrame Allocatorは、生成時に正のMemory Pool SizeをByte単位で受け取る。

これらの容量は用途ごとに必要なMemory Budgetが異なり得るため、General Memory PoolのようなBinary全体の固定設定とは区別する。生成時に容量を確定し、AllocatorのLifetime中にPoolを拡張する仕組みは設けない。

Subsystem AllocatorのBudgetは、Subsystemの構築・利用中にReset / Rollbackで解放されていないAllocationを対象とする。Frame AllocatorのBudgetは、次のResetまでに確保するAllocationの累積量を対象とする。

Memory Tag別に集計するLogical Allocation Sizeは、Callerが要求したPayload Sizeの総量である。一方、実際のPool内の消費量にはAllocation Mechanismに応じてBlock MetadataやAlignment Paddingが含まれ得る。Pool Sizeを決定する際は、要求Payloadの総量だけでなく、これらのMemory管理上の消費量を考慮する。

Subsystem AllocatorとFrame AllocatorのBacking PoolはGeneral Memory Pool内から取得する。従ってGeneral Memory Poolには、これらのPool、Allocator Object、GPU AllocatorのCPU-side Metadata、およびその他のGeneral Allocationsが収まる必要がある。

General AllocatorではChild AllocatorのBacking Pool全体を1つのGeneral AllocationとしてAccountingし、Child AllocatorではそのPool内のAllocation Sizeを別にAccountingする。これらのLogical Accountingは異なる階層の観測値であり、単純に加算してMemory消費量を求めるものではない。

### 3.4 GPU Buffer Capacity

GPU AllocatorおよびGPU Buffer Managerには、管理対象となる論理Byte Capacityを生成時に指定する。

GPU Buffer ManagerはこのCapacityをAllocatorとGPU Bufferの両方に使用する。Capacityは格納可能なByte数を制約するものであり、最大同時Allocation数とは異なる設定値である。

Bufferの容量は生成後に固定される。GPU Storage Budgetを設定する際は、要求Payloadの総量だけでなく、RangeのAlignment調整によって消費される論理Byte数も考慮する。

### 3.5 最大同時Allocation数とCPU-side Node Pool

Range Allocatorの`max_allocation_count`は、同時に生存する個別Allocation数の上限を表す。

同じByte Capacityを持つ論理Poolでも、少数の大きなRangeを管理する場合と、多数の小さなRangeを管理する場合では必要なAllocation Metadataの量が異なる。そのためPool Sizeだけでは、GLCEの用途に応じたCPU-side管理情報の必要量を決定できない。

Pool Sizeと最小Allocation単位から理論上可能な最大Allocation数を導出することもできるが、その数を基準にNode Poolを確保すると、実際には必要のない多数のNodeを事前確保することになり得る。

そこでGLCEでは、GPU側のByte Capacityと最大同時Allocation数を独立した設定値とする。これにより、GPU Storage BudgetとCPU-side Node PoolのBudgetを、想定する用途に合わせて個別に設定できる。

この設定値から、Allocation状態を管理するNode Poolの必要数を決定できる。FREE RangeとALLOCATED Rangeを交互に配置し、両端にもFREE Rangeが存在する場合が、一定のAllocation数に対して最も多くNodeを必要とする配置である。

従って、最大Allocation数をNとすると、Node Poolは最大N個のALLOCATED RangeとN + 1個のFREE Rangeを表現できるように確保する。

```text
max_node_count = 2 * max_allocation_count + 1
```

Node Poolを生成時にGeneral Allocatorから一括確保するため、通常のAllocation / Freeで新しいCPU Memoryを確保する必要がない。特にFreeは既存のALLOCATED Nodeを使用して処理でき、Freeのために追加Nodeを確保する必要がない。

最大同時Allocation数は、個々のBuffer内で同時に生存させるRange数を基準に設定する。過去のAllocation回数の累計上限を意味するものではない。Byte Capacityに余裕があってもAllocation数上限に達すれば新規Allocationはできない。反対にAllocation数に余裕があっても必要な連続領域を確保できるとは限らない。

Linear Range AllocatorはPer-allocation MetadataやNode Poolを必要としないため、最大同時Allocation数という設定を持たない。

### 3.6 Alignment Configuration

CPU AllocatorのAlignmentはMemory基盤側の共通契約とし、一般のCallerに設定させない。

GPU AllocatorはCPU PointerではなくByte Offsetを扱うため、用途に応じた正の整数Alignmentを使用する。例えば、VertexまたはIndexの要素境界に従ってMemoryを区切る場合、対応する要素のByte SizeがBuffer内部で必要となるAlignmentを決定する。

Range Allocatorは生成時の固定Base Alignmentを使用し、Linear Range AllocatorはAllocationごとのAlignmentを受け取る。両GPU Buffer Managerは生成時に決めた固定Base Alignmentを全Writeに適用する。

具体的なAlignment Contractは第9章を参照する。

---

## 4. General Allocator

General Allocatorは、GLCE Process全体で共有する汎用CPU-side Allocatorである。

### 4.1 OwnershipとLifetime

Process-wide Singletonとして存在し、General Memory Poolを所有する。Backing Storageの取得方式およびCapacityはBuild Configurationに従う。

他のAllocatorやResourceがGeneral Allocatorから取得したStorageを使用している間、General Allocatorは利用可能でなければならない。利用終了後はGeneral Allocatorが自身のBacking Storageを終了する。

General Allocatorから取得するAllocationはProcess Lifetimeに限定しない。各Allocationを独立したLifetimeで管理し、必要な時点で個別にFreeできる。

### 4.2 Allocation Mechanism

内部のAllocation MechanismにはFree List Allocatorを使用する。任意の順序で取得・解放されるAllocationを管理できるため、Lifetimeが独立したResourceのStorageに適している。

個別のAllocation / FreeとMemory Tag別のLogical Accountingを提供する。Allocation成功時は要求PayloadをZero-clearする。正常なFreeに必要なAllocation情報を内部のFree List Allocatorで管理する。

### 4.3 GLCE内での用途

General Allocatorは、個別に生成・解放する必要があり、SubsystemやFrameなどの共通のLifetime Boundaryで一括管理できないCPU-side Storageに使用する。

---

## 5. Subsystem Allocator

Subsystem Allocatorは、ApplicationやEngine Subsystemの長寿命Storageをまとめて管理するためのAllocatorである。

### 5.1 OwnershipとLifetime

Allocator ObjectとBacking Memory PoolをGeneral Allocatorから取得する。Subsystem AllocatorがBacking Memory Poolを所有し、内部のLinear AllocatorがそのPoolを借用・管理する。

Subsystem AllocatorはGlobal Singletonではない。利用するownerが生成・破棄を担当する。現在のGLCEではApplicationがSubsystem Allocatorを生成・所有し、そのLifetime内で各Subsystemへ利用させる。

Subsystem Allocatorが管理するStorage上に構築されたObjectを個別にDeinitializeすることと、そのBacking Storageを解放することは別のOperationである。

### 5.2 Allocation Mechanism

個々のAllocationのLifetimeを共通のSubsystem Lifetimeにまとめられるため、Linear Allocatorを使用する。AllocationごとにMetadataを保持せず、個別Freeを提供しない。Allocation成功時は要求PayloadをZero-clearする。

- 一括してAllocation Stateを初期化する場合はResetを使用する。
- 過去のAllocation Stateへ戻る場合はRollback Point / Rollbackを使用する。
- Logical AccountingはReset / Rollbackに対応して初期化・復元する。

Rollback Pointは取得元Allocatorに対して有効な時点のSnapshotとしてCallerが管理する。Resetや先行Rollbackによって無効になったPointを再利用しない。

Reset / RollbackはBacking Poolの解放ではなく、対象Allocationの論理Lifetimeを終える操作である。そのStorageを使用しているObjectや独立して取得したResourceが、自動的にDeinitialize / Destroyされることを意味しない。

### 5.3 GLCE内での用途

Subsystem Allocatorは、Subsystemと共通のLifetimeを持ち、個別のStorage解放を必要としないCPU-side Storageに使用する。

---

## 6. Frame Allocator

Frame Allocatorは、あるFrameの処理で必要となり、共通のLifetime Boundaryで一括して無効化できるCPU-side Temporary Storageを管理するためのAllocatorである。

### 6.1 OwnershipとLifetime

Allocator ObjectとBacking Memory PoolをGeneral Allocatorから取得する。Frame AllocatorがPoolを所有し、内部のLinear Allocatorが借用・管理する。

Frame AllocatorはGlobal Singletonではない。利用するownerがAllocator ObjectのLifetimeとReset Timingを決定する。

Backing Pool自体は複数Frameにわたって再利用する。各Frame内のAllocationのLifetimeと、Frame Allocator / Backing PoolのLifetimeは区別する。

### 6.2 Allocation Mechanism

Linear Allocatorを使用し、個別Freeは提供しない。現在のFrame Allocatorの公開APIはAllocationとResetを提供し、Rollback Point / Rollbackは提供しない。

ResetはAllocation StateおよびLogical Accountingを初期状態へ戻す操作であり、Backing Poolを解放するものではない。Reset前のAllocationは以後使用しない。

Frame AllocatorのAllocation成功時には要求されたPayload領域をZero-clearする。下位のLinear AllocatorによるBump Allocation自体の計算量と、Zero-clearを含む上位Allocation全体の計算量は区別する。

### 6.3 GLCE内での用途

Frame Allocatorは、Frame単位のLifetime Boundaryで一括して無効化できるCPU-side Temporary Storageに使用する。現在のGLCEではRender Packetが主な利用対象である。

---

## 7. Low-level Allocators

Low-level Allocatorは、Callerから提供される実CPU Memory Pool上でAllocation Mechanismを提供する。

Pool自体を所有せず、Memory Tag、Application / Subsystem / Frame等の上位Lifetime Policyを持たない。Storageの取得・解放はPoolのownerが担当する。

### 7.1 Free List Allocator

Free List AllocatorはGeneral AllocatorのAllocation Mechanismとして使用する。

BlockごとのMetadataを保持し、First-fitによるAllocation、BlockのSplit、Freeおよび隣接Free BlockのCoalesceを行う。

このMechanismによって、各Allocationを独立したLifetimeで管理し、任意の順序でFreeできる。現在生存するAllocationのPayload先頭かどうかや、Allocation Size等の情報を判定できる。

Block MetadataとAlignment Paddingのため、Pool内で消費するPhysical SizeとCallerが要求するPayload Sizeは一致するとは限らない。

### 7.2 Linear Allocator

Linear AllocatorはSubsystem AllocatorおよびFrame AllocatorのAllocation Mechanismとして使用するBump Allocatorである。

```text
memory_pool                         pool_end
    │                                   │
    ├─────────────────┬─────────────────┤
    │ in-use range    │ unused range    │
    └─────────────────┴─────────────────┘
                      ^
                   head_ptr
```

Per-allocation Metadataを持たず、Pool内の現在の消費位置を管理する。個別Freeを必要としない用途では、AllocationごとのBlock管理やFree Range探索を持つ必要がない。

ResetまたはRollbackで消費位置を戻すことにより、複数のAllocationをまとめて無効化できる。Reset / RollbackはBacking StorageのByte内容を消去する操作ではない。

Pointerについて判定できるのは、現在のIn-use RangeへのMembershipである。

```text
memory_pool <= ptr < head_ptr
```

In-use RangeにはAlignment Paddingも含まれ得る。Allocation Payloadの先頭、Boundary、Requested Size、Allocation Identity、Historical Livenessは判定できない。

---

## 8. GPU Allocators

### 8.1 Logical Range Management

GPU AllocatorはCapacityで表される論理領域`[0, capacity)`のByte Rangeを管理する。

GPU AllocatorによるFree / Reset / Rollbackは論理Allocation Stateを変更する操作であり、GPU Buffer ObjectやBuffer Storageの解放を伴わない。論理RangeとGPU Buffer ResourceのLifetimeは独立して管理する。

### 8.2 Range Allocator

Range Allocatorは、異なるLifetimeを持つ論理Rangeの個別Allocation / Freeを提供する。

固定Base Alignmentを持ち、要求SizeをAlignmentの整数倍まで切り上げた上で、First-fitによって必要な連続Free Rangeを探索する。Split / CoalesceによってRangeを管理する。

Allocator ObjectおよびNode PoolはGeneral Allocatorから取得する。Node Poolは生成時の最大同時Allocation数に基づき事前確保する（第3.5節）。

Allocation成功時には、Owner、Node Index、Byte Offset、Allocated Sizeを含むAllocation Descriptorを返す。これを利用してFree対象を特定する。Allocation Identityを管理するが、解放後に同じDescriptor情報が別のAllocationへ再利用された場合のHistorical Identityまで保証するものではない。

**GLCE内での用途**

GPU Buffer ManagerのAllocation Mechanismとして使用する。個別のLifetimeを持つResourceのVBO / EBO上のRangeを管理する用途に適している。

### 8.3 Linear Range Allocator

Linear Range Allocatorは、共通のLifetime Boundaryでまとめて無効化できる論理Rangeを管理するBump Allocatorである。

Allocator ObjectをGeneral Allocatorから取得する。Per-allocation MetadataやNode Poolを必要とせず、主に容量と現在の消費位置を管理する。

```text
0                     head_offset             capacity
├─────────────────────────┼─────────────────────────┤
│ consumed range          │ unused range            │
```

Allocation時は開始Offsetを指定Alignment境界へ調整し、そのOffsetから要求Byte数を確保する。開始位置の調整で生じるPaddingも消費Rangeに含む。

要求SizeをAlignment単位に切り上げる方式ではない。従ってHead Offsetが次回Allocationの要求Alignment境界にあるとは限らない。

ResetはHead Offsetを0へ戻す。RollbackはCallerが取得したOffset SnapshotまでHeadを戻す。

Rollback Pointには取得元AllocatorやGenerationを保持しない。Callerは同じAllocatorから取得した変更されていないPointを使用し、Resetや先行Rollbackによって無効になったPointを再利用しない。

Per-allocation Identityおよび個別Freeは提供しない。通常のAllocation / Reset / RollbackのRange管理はAllocation数に依存しないO(1) Operationである。この性質は上位の転送、同期、追加Validationを含めた実行時間の保証ではない。

**GLCE内での用途**

Linear GPU Buffer ManagerのAllocation Mechanismとして使用する。共通のLifetime Boundaryで一括して無効化できるRangeや、個別Freeを必要としない不変Bufferの管理に適している。

### 8.4 GPU Buffer Managerとの関係

| | GPU Buffer Manager | Linear GPU Buffer Manager |
|---|---|---|
| Allocation Mechanism | Range Allocator | Linear Range Allocator |
| Allocation結果の表現 | Allocation Descriptor | Byte Offset |
| Rangeの解放単位 | 個別Free | Reset |
| 主な利用対象 | 個別Lifetimeを持つResource | 共通Lifetimeを持つResource |

GPU Buffer Managerは対応するAllocatorおよびGPU Buffer Resourceを所有する。GPU Allocatorは自身の管理情報を所有するが、GPU Buffer Storageは所有しない。

VBOとEBOを利用する場合も、それぞれ独立したManager InstanceとしてCapacity、Alignment、Allocation State、Lifetimeを管理する。

Allocation後に上位の処理が回復可能な失敗となった場合、対応するAllocatorのFree / Rollbackを用いて論理Allocation Stateを復元できる。

---

## 9. Alignment

### 9.1 CPU-side Alignment

CPU-side Allocatorが返すAllocationは、原則として`alignof(max_align_t)`に整列する。

各Callerが任意のAlignmentを指定するModelは採用せず、Memory基盤側で共通のAlignment Contractを持つ。

High-level Allocatorが使用するBacking Storageは、下位AllocatorのAlignment Requirementを満たさなければならない。Embedded用Static Storageもこの要件を満たすように確保する。

### 9.2 GPU-side Alignment

GPU AllocatorのAlignmentは論理Byte Offsetに対する契約であり、CPU PointerのAlignmentとは異なる。

Range Allocatorは任意の正整数の固定Base Alignmentを生成時に受け取る。Allocated Rangeの開始Offsetおよび実確保Sizeはその整数倍となる。管理する総Capacity自体がBase Alignmentの整数倍であることは要求しないため、末尾に使用できない端数が生じ得る。

Linear Range AllocatorはAllocationごとに任意の正整数Alignmentを受け取る。開始OffsetをAlignment境界に調整し、要求Size自体は切り上げない。

両GPU Buffer Managerは、生成時に決定した固定Base Alignmentを各Writeに適用し、Write Sizeをその整数倍に制約する。対応するVertex / Index Layoutを知る上位moduleがBase Alignmentを決定する。

Alignmentを固定することで、一つのBuffer内での要素の配置とByte Offsetの解釈を単純に保てる。CPU Pointer用Alignmentと異なり、Vertex Stride等の任意の正整数を必要とするため、GPU側に2の累乗という一律の制約を設けない。

---

## 10. Allocation-level Validation Authority

`engine/memory`はGLCE内部におけるAllocation-level ValidationのAuthorityである。

Allocatorが保持するMetadataおよびAllocation Semanticsに応じて、検証可能な情報の範囲が異なる。

| Allocator | 判定可能な情報 | 判定できない情報 |
|---|---|---|
| General / Free List Allocator | 現在生存するAllocationのPayload先頭、Allocation-level情報 | 同一Addressが再利用された場合のHistorical Identity |
| Subsystem / Frame / Linear Allocator | 管理するPoolの現在のIn-use RangeへのMembership（公開Queryの提供範囲は各API仕様に従う） | Payload先頭、個別Allocation Size、個別Allocation Identity、Historical Liveness |
| Range Allocator | 自身が管理する論理Range、Allocation Metadata、現在のAllocation Descriptorの対応 | 解放後に同じDescriptor情報が再利用された場合のHistorical Identity |
| Linear Range Allocator | Capacity、Head Offsetおよび現在の論理範囲の整合性 | Per-allocation Identity、個別Allocation Boundary、Historical Liveness |

上位moduleのValidatorは、該当するMemory moduleが提供するAllocation Queryを信頼してよい。

ただし、Allocatorが管理していないAllocation情報の存在を仮定しない。例えば、Linear AllocatorのIn-use RangeへのMembershipは、Pointerが有効なObjectの先頭を指すことを証明するものではない。

Validatorの実行位置、深度、Result分類、Corruption検出後の扱い等は[validation_policy.md](validation_policy.md)を正本とする。

---

## 11. Memory Validation Trust Boundary

Memory基盤は、Allocation-level Validationに関するGLCE内部のTrust Boundaryである。

```text
Upper-layer module / Validator
          │
          │ Allocation Query
          ▼
      engine/memory
=================================
 Allocation-level Trust Boundary
=================================
          │
          ├─ Free List Allocator metadata
          ├─ Linear Allocator state
          ├─ Range Allocator metadata
          └─ Linear Range Allocator state
```

各AllocatorのValidatorは、既知のBacking Memory Range、論理Capacity、Physical Layout、Head Position、Metadata間の整合性等に基づき、自身が管理する状態の破損を検査する。

Allocator自身のMetadataが完全に無傷であることを、別のAllocatorへ再帰的に問い合わせ続けて証明する構造にはしない。

Subsystem Allocator、Frame Allocator、GPU Allocator等がGeneral Allocatorから取得するCPU-side StorageのAllocation ValidityにはGeneral AllocatorのQueryを利用できる。これは既存のStorage Authorityに検証を委譲するものであり、Allocator Metadataの完全性を再帰的に証明することを意味しない。
