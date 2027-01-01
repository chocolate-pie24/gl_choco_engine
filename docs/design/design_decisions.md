<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# GLCE Design Decisions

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

最終更新: 2026-12-30

この文書は、GLCEで確定した重要な設計判断と、その判断理由・却下案・見直し条件を記録する。

一般化されたCoding StyleやValidation Policyそのものは、それぞれの正本文書へ集約し、本書では再記載しない。
本書には、GLCE固有のarchitecture、ownership、module boundary、implementation choiceと、その判断に至った理由を残す。
一般policyへ依存する個別Decisionでは、必要に応じて正本文書を参照する。

---

## Decision: 将来の独立subsystemはprocess isolationとmessage passingを基本とする

**Status:** Accepted  
**Date:** 2026-08-26  
**Scope:** System Architecture / Process Isolation / Concurrency

### Decision

GLCEでは、将来Network、IPC、external device等の独立subsystemを追加する際、Engine内部へshared mutable stateを持つthreadを増やすことを基本方針としない。

独立した責務は必要に応じて別processへ分離し、subsystem間はexplicitなmessage / protocolで連携する。

GLCE Engineは、別の明確な性能要件によってparallelismが必要と判断されるまで、single-thread executionを基本とする。

process間では通常のpointerやprocess-local objectを共有せず、command、ID、value、state snapshot、result等のsemantic dataを交換する。

### Context

将来UDP / network communicationやexternal controller連携を追加した場合、I/OのためだけにEngine内部へthread、mutex、atomic、shared mutable stateを広げる設計と、subsystemを独立processへ分離する設計のどちらを基本とするかを決める必要があった。

GLCEではrenderer、registry、allocator等のmutable stateを予測可能な逐次実行モデルで扱うことを重視している。また、工場設備やcontroller分散を想定すると、描画Engineとcommunication / equipment I/Oが同一address spaceに存在することを前提にしない構造が適している。

### Rationale

- Engine内部のmutable stateへthread synchronizationを広げずに済む。
- subsystemごとのmemory ownershipとfailure boundaryをaddress space単位で分離できる。
- network / equipment I/O等を別controllerへ配置できる。
- subsystem failureが直接Engine memory corruptionへ波及する範囲を制限できる。
- subsystem間の結合点をinternal objectではなくprotocol contractへ固定できる。
- Engine内部ではpredictableなsingle-thread execution modelを維持できる。

### Rejected Alternatives

- Network I/O等の追加に合わせてEngine内部をmulti-thread化する。
  - communication要件を理由にRenderer / Registry / Allocator等へthread-safety requirementが波及する。
- shared memoryをsubsystem間の通常contractとする。
  - ownershipとsynchronization boundaryがprocess境界を越えて曖昧になる。
- process間でEngine内部objectやprocess-local handleを直接共有する。
  - address-space isolationとprotocol boundaryを崩す。
- Engine public C APIをそのままRPC / wire protocolへ1:1変換する。
  - process boundaryに不要なinternal representationを漏らす。

### Consequences

- 将来の独立subsystemは、同一process内のthreadではなく別processとして実装できる構造を優先する。
- Engine stateのauthorityはEngine process内に置き、外部processはcommand / query / notificationで操作する。
- protocolとtransportは分離し、TCP / UDP / Unix domain socket等の具体的選択は実装要求が生じた時点で決める。
- per-vertex等の細粒度なEngine internal operationをprocess boundaryへ出さず、coarse-grainedなsemantic operationを基本とする。
- supervisor、restart policy、serialization format、message versioning等は現時点では未確定のままDesign Notesで扱う。

### Revisit Conditions

- 明確な性能要件によってEngine内部parallelismが必要となり、process分離だけでは要求を満たせない場合。
- shared memoryが必要なlatency / throughput requirementが具体的に生じた場合。
- deployment modelが単一processへ恒久的に固定され、process isolationを維持する価値が失われた場合。

### Related Documents

- `design_notes.md`

---

## Decision: Texture RegistryをCPU / GPU Texture Resourceのownership commit boundaryとする

**Status:** Accepted  
**Date:** 2026-08-30  
**Scope:** Texture / Resource Ownership / Registration

### Decision

Texture importでは、Pipelineをregistration完了までのtemporary ownerとし、Texture Registryへの登録成功を長寿命ownershipのcommit boundaryとする。

基本flowは以下とする。

```text
BMP Loader / solid-color generator
        ↓ temporary pixels
CPU Texture Resource
        ↓ pixel dataを一時borrow
GPU Texture Resource
        ↓
Texture Registry entry
    owns resource name
    owns CPU Texture Resource
    owns GPU Texture Resource
```

CPU Texture Resourceはdecoded pixel dataと画像metadataを所有する。
GPU Texture Resourceはbackend textureを所有し、upload完了後にCPU pixel dataや画像metadataを重複保持しない。

Registry登録成功時にCPU / GPU ResourceのownershipをRegistryへmoveし、それ以前のfailureではPipelineがその時点で所有するtemporary resourceを処理する。

### Context

Texture importはdecode、CPU resource生成、GPU upload、Registry registrationという複数段階を持つため、途中段階ごとのownerを曖昧にするとleak、double-free、入力resourceの不意な消費が起きやすい。

またBMP file由来とsolid-color生成ではsourceが異なる一方、CPU Resource生成後のownership flowは共通である。

### Rationale

- 長寿命resource ownershipのcommit pointをRegistry registrationへ一本化できる。
- Pipelineを短命なtransaction coordinatorとして保てる。
- CPU / GPU Resource間でpixel dataや画像metadataのauthorityを重複させずに済む。
- registration failure時に、ownershipがどこにあるかを段階ごとに明確にできる。
- source種別が異なっても、CPU Resource生成後のownership flowを共有できる。

### Rejected Alternatives

- Pipelineが登録後もCPU / GPU Resourceのownershipを保持する。
  - Registryとの二重ownershipになる。
- GPU Texture ResourceがCPU pixel dataや画像metadataをupload後も保持する。
  - 同じ事実のauthorityがCPU / GPU Resourceへ重複する。
- BMP importとsolid-color生成をNULL path等のsentinelで単一source APIへ押し込める。
  - source semanticsが異なる処理を不自然なparameter stateで表すことになる。
- Registry登録前にcallerへ部分構築済みresourceを公開する。
  - ownership transactionの途中状態がpublicへ漏れる。

### Consequences

- Texture Registry entryはresource name、CPU Resource、GPU Resourceを一体として所有する。
- Pipelineはregistration成功後にCPU / GPU Resourceを破棄しない。
- CPU Resourceはpixel dataのauthority、GPU Resourceはbackend textureのauthorityとなる。
- BMP importとsolid-color importは別APIとして扱いつつ、CPU Resource生成後は同じownership transactionを使用する。

### Revisit Conditions

- CPU-side texture dataを登録後に保持しないstreaming architectureへ移行する場合。
- GPU resource lifetimeをRegistryとは別のcache / residency managerが所有する場合。
- texture asset identityとruntime GPU residencyを分離するresource modelへ変更する場合。

### Related Documents

- `design_notes.md`

---

## Decision: File I/Oは`filesystem` / `fs_stream` / `fs_path` / Applicationへ責務分離する

**Status:** Accepted  
**Date:** 2026-08-31  
**Scope:** Filesystem / Stream / Path Architecture

### Decision

File I/Oとpath constructionの責務を以下へ分離する。

```text
Application
    owns project / asset location policy
        ↓
fs_path
    owns completed path construction
        ↓
Loader / Shader / Pipeline
    consumes completed path
        ↓
fs_stream
    owns Application-facing file session
        ↓
filesystem
    owns raw file I/O state
```

`filesystem`はEngine内部moduleとし、raw file handle、open mode、raw file position等のauthorityを持つ。

`fs_stream`は一つの`filesystem_t`をexclusive ownershipし、Application-facingなfile sessionを表す。

`fs_path`は一つの完成済みpath stringを所有し、filepath / filename / extension / fullpathを別々のpersistent fieldとして重複保持しない。

Loader / Shader / Pipelineは完成済みpathを呼び出し中だけ利用し、project root推測やpath joinを行わない。

### Context

旧構造では`fs_utils`と`filesystem`の間でfile stateやopen modeの責務が重なり、path constructionもLoader側まで分散していた。

このため、file session、raw I/O、path ownership、asset location policyをどこが所有するかを分離する必要があった。

### Rationale

- raw file stateのauthorityを`filesystem`へ一元化できる。
- Applicationからraw filesystem implementationを隠せる。
- file sessionを`fs_stream`へ集約し、同一fileについて複数objectがstateを重複保持することを避けられる。
- path constructionとresource format parsingを分離できる。
- Loaderをproject layoutや`fs_path_t`へ依存させず、完成済みpathで再利用できる。
- 将来write / seek / buffer等を追加しても責務境界を維持しやすい。

### Rejected Alternatives

- 旧`fs_utils`でpath情報、mode、filesystem stateをまとめて保持し続ける。
  - 同じfile sessionのauthorityが複数moduleへ分散する。
- Applicationへ`filesystem_t`を直接公開する。
  - raw I/O implementationがApplication boundaryへ漏れる。
- Loaderごとにproject root推測やpath joinを行う。
  - asset location policyがformat-specific moduleへ分散する。
- read / write / existence queryごとに独立したstateful file objectへ分割する。
  - 一つのfile sessionを複数moduleへ分断する。

### Consequences

- `filesystem_t`はEngine内部に閉じる。
- `fs_stream_t`がApplication-facing file sessionのownerとなる。
- open modeのruntime authorityは`filesystem_t`に置く。
- Loaderは完成済みpath stringだけを受け取り、path objectを保持しない。
- existence query等のfile state queryを追加する場合も、path valueの責務ではなくI/O責務として扱う。

### Revisit Conditions

- Virtual Filesystem、archive、mount point、resource search path等を導入し、現在のfile session abstractionでは不足する場合。
- async I/Oやstreaming I/Oによってfile sessionのownership modelを再定義する必要が生じた場合。

### Related Documents

- `design_notes.md`

---

## Decision: Asset path policyはApplicationが所有し、Loaderへ完成済みpathを渡す

**Status:** Accepted  
**Date:** 2026-08-31  
**Scope:** Filesystem / Asset Location / Path Policy

### Decision

GLCE repository内assetのlocation policyはApplicationが所有する。

Applicationはexecutable directoryを基準にproject / asset locationを決定し、`fs_path`でresourceごとの完成済みpathを構築する。

Loader / Shader / Pipelineには`fs_path_t`そのものではなく、完成済みpath stringを渡す。

現在のrepository layoutでは、概念的に以下を使用する。

```text
executable_directory = project_root/glce/bin
project_root         = executable_directory/../..
asset_root           = project_root/assets
```

project rootを`.git`、Makefile、`LICENSE`等のmarker探索で推測せず、現在はlexical path policyとして扱う。

### Context

runtime current working directoryに依存したasset pathでは、起動方法によって同じbinaryがresourceを読めなくなる。

一方、Loaderがproject rootやasset layoutを知る構造にすると、resource format処理とApplicationのdeployment policyが結合する。

### Rationale

- runtime CWDに依存せず同じassetへ到達できる。
- project / asset layoutというApplication policyをLoaderから分離できる。
- Loaderをfile dialog、command line、temporary file等の別sourceから得た完成済みpathにも再利用できる。
- project root discovery mechanismを導入せず、現在のrepository contractを単純に表現できる。
- path objectのlifetimeをApplication側へ閉じ、下位moduleは必要な文字列だけをborrowできる。

### Rejected Alternatives

- Loader内で`../assets/...`等のCWD-relative pathをhard-codeする。
- Loaderへfilepath / filename / extensionを別々に渡して再結合させる。
- `.git`等のmarkerを探索してproject rootをruntime推測する。
- Loaderへ`fs_path_t`を渡し、path policyやpath object semanticsへ依存させる。
- 現段階で`realpath`、symlink解決、resource search path等を必須化する。

### Consequences

- Application codeではassetのlogical relative pathを指定する。
- Loader / Shader / Pipelineは完成済みpathを保持・再結合しない。
- 現在のpath constructionはlexicalであり、filesystem canonicalizationを責務に含めない。
- Windowsのseparator変換やexecutable directory取得は、Windows対応workとして追加する。

### Revisit Conditions

- repository layout以外のasset deploymentを正式supportする場合。
- install prefix、package resource、archive、mount point、search path等が必要になった場合。
- Application外のresource locator serviceを導入する場合。

### Related Documents

- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: Geometry resource identityはRegistryが所有しCPU Geometryへ埋め込まない

**Status:** Accepted  
**Date:** 2026-09-02  
**Scope:** Geometry / Resource Identity / Registry Ownership

### Decision

Geometry CPU Resourceはgeometryそのもののdataだけを所有し、resource nameを保持しない。

resource nameはGeometry Registry entryがresource identityとして所有する。

基本ownershipは以下とする。

```text
Geometry CPU Resource owns:
    vertices
    vertex_count
    geometry-specific data

Geometry Registry entry owns:
    resource_name
    CPU Geometry
    allocation descriptor
```

CPU GeometryはRegistryへ登録される前後で同じdata modelを維持する。

### Context

従来はresource nameをCPU Geometry側へ持たせる構造があり、geometry dataとRegistry identityが同一objectへ混在していた。

しかしresource nameは幾何データそのものではなく、Registry上でresourceを検索・識別するためのidentityである。

### Rationale

- Geometry dataとRegistry identityの責務を分離できる。
- Registry登録前のGeometryにも不要なidentity fieldを要求せずに済む。
- 同じGeometry dataを別identityで扱う場合にもdata modelを変更する必要がない。
- resource nameのauthorityをRegistryへ一元化できる。
- CPU Geometryからname string ownershipと関連APIを除去できる。

### Rejected Alternatives

- CPU Geometry自身がresource nameを所有する。
  - Geometry dataとRegistry identityが混在する。
- RegistryとCPU Geometryの両方が同じresource nameを保持する。
  - identityのauthorityが重複する。
- Pipelineがresource nameを長寿命stateとして保持する。
  - orchestration layerへidentity ownershipが漏れる。

### Consequences

- line / lit / point / UI Geometry CPU Resourceはname fieldを持たない。
- Geometry Registryがresource nameとCPU Geometryを一体として管理する。
- Pipelineはregistration時にidentityとしてnameをRegistryへ渡すが、CPU Geometryへ埋め込まない。

### Revisit Conditions

- Geometry object自体がRegistry外でも永続的なasset identityを必要とするmodelへ変更する場合。
- Registry identityとasset identityを別概念として導入する場合。

### Related Documents

- `design_notes.md`

---

## Decision: Geometry CPU ResourceはFAMではなくowned vertex allocationを使用する

**Status:** Accepted  
**Date:** 2026-09-02  
**Scope:** Geometry / CPU Resource / Memory Layout

### Decision

Geometry CPU Resourceの可変長vertex dataにはFlexible Array Memberを採用せず、`vertex_count + owned vertices pointer`による独立allocationを使用する。

Geometry object本体とvertex storageを別allocationとして扱う。

### Context

Geometry CPU Resourceのowned vertex arrayをobject本体へ連続配置する案としてFlexible Array Memberを利用できる。

一方、将来Geometry objectが複数の可変長fieldを持つ可能性や、allocation strategyを変更する可能性を考えると、FAMによってphysical layoutを固定することには制約がある。

### Rationale

- 将来複数の可変長fieldを追加する場合にobject layoutを硬直化させない。
- vertex storageのallocation strategyをobject本体から分離できる。
- Geometry typeごとのdata model拡張余地を維持できる。
- FAM化だけではraw pointer corruptionに対する安全性問題は解決しないため、layout変更をmemory-safety対策として扱わない。

### Rejected Alternatives

- Geometry object末尾にFlexible Array Memberとしてverticesを連続配置する。
  - object layoutとallocation strategyが一体化し、複数variable-length fieldへの拡張が難しくなる。
- pointerを排除すること自体をvalidator安全性の主要対策とする。
  - memory safetyの診断問題とresource layoutの問題を混同する。

### Consequences

- Geometry CPU Resourceはvertex arrayをexclusive ownershipするpointer fieldを持つ。
- constructorは入力vertex arrayからGeometry-owned storageを作成する。
- vertex storageのallocation metadata強化はMemory System側の整備と独立して進められる。

### Revisit Conditions

- profile結果からsingle-allocation layoutが明確に必要になった場合。
- Geometry data modelが固定され、FAMの制約が問題にならないことが確認できた場合。
- custom arena / packed asset representation等へdata layoutを全面変更する場合。

### Related Documents

- `design_notes.md`

---

## Decision: `camera_t`はinternal primitiveとしgeneric Camera abstractionを先行導入しない

**Status:** Accepted  
**Date:** 2026-09-07  
**Scope:** Camera / Abstraction Boundary

### Decision

`camera_t`はCamera種別共通のlow-level state / matrix処理を提供するEngine内部primitiveとし、generic public Camera interfaceとして扱わない。

現時点ではFlight Cameraをconcrete Cameraとして実装し、将来のCamera種別を想定した以下のgeneric abstractionは導入しない。

- generic `camera_registry_t`
- Camera typeを隠すvtable / Strategy / type-erasure
- generic Camera Pipeline
- 将来利用だけを目的としたgeneric Camera public interface

Orbit Camera等の別Camera種別を追加した後、実際の重複または共通contractが確認できた時点で共通化を再検討する。

### Context

Flight Camera設計時点では、将来別Camera種別を追加する可能性はあるものの、実装済みconcrete CameraはFlight Cameraだけだった。

この段階でgeneric abstractionを先行導入すると、実際の共通性ではなく予測に基づくinterfaceを固定することになる。

### Rationale

- 実在する共通機能だけを`camera_t`へ置ける。
- Flight Camera固有command / keybind / movement behaviorをcommon Cameraへ漏らさずに済む。
- 将来Camera種別の設計を、先行したgeneric interfaceへ無理に合わせる必要がない。
- abstraction layer、vtable、generic registry等の複雑性を実需要が生じるまで導入せずに済む。

### Rejected Alternatives

- Flight Cameraしか存在しない段階でgeneric `camera_registry_t`を導入する。
- vtable / StrategyによってCamera種別を最初からtype-erasureする。
- Camera Pipelineやgeneric Camera facadeを先行実装する。
- `camera_t`をApplication向けgeneric public interfaceとして公開する。

### Consequences

- Applicationはinternal `camera_t`を直接扱わず、concrete Camera APIを利用する。
- `camera_t`にはposition、frustum、matrix / cache等の実際に共通するlow-level責務だけを置く。
- 新しいCamera種別はまず独立concrete moduleとして実装する。

### Revisit Conditions

- Orbit Camera等、2種類以上のconcrete Cameraで明確な共通API / ownership modelが確認できた場合。
- ApplicationがCamera種別をruntime polymorphismで扱う具体的要件が生じた場合。

### Related Documents

- `design_notes.md`

---

## Decision: Camera identityはRegistry、active selectionとkeybinding policyはApplicationが所有する

**Status:** Partially Superseded（Camera identity分離は維持、active selection / keybinding policyのOwnerを2026-11-13にSceneへ移管）  
**Update (2026-11-13):** Active Cameraの選択・Key Binding・Camera操作・Resizeへの反映は、現在のScene構造では各Sceneが所有するPolicyへ移行した。Sample Robot Sceneは`flight_camera_t`を直接生成・所有し、Flight Camera Registryを介さずに利用する。Registryを使用する場合のresource identity / ownership authorityの分離、およびConcrete Camera自身へactive selectionや具体的Key Layoutを埋め込まない原則は維持する。以下の「Application owns」は2026-09-07時点の構造を記録したものであり、現行Sample RobotのStorage Ownerを表さない。

**Date:** 2026-09-07  
**Scope:** Camera / Identity / Application Policy

### Decision

Flight Camera object自身のbehavior / stateと、Registry identityおよびApplication policyを分離する。

```text
Flight Camera owns:
    camera_t
    command state
    keybind-independent Camera behavior

Flight Camera Registry entry owns:
    resource_name
    flight_camera_t

Application owns:
    active Camera selection
    key → Flight Camera command mapping
    framebuffer resize policy
```

`flight_camera_t`自身はresource nameやactive / main Cameraという概念を持たない。

### Context

Camera redesignでは、Camera objectへresource identity、active selection、具体的key layoutまで集約することも可能だった。

しかしこれらはCamera behaviorそのものではなく、Registryでの検索identityまたはApplication側の利用policyである。

### Rationale

- Camera behaviorとresource identityを分離できる。
- Registryをresource nameとCamera ownershipのsingle authorityにできる。
- active CameraというApplication-specific conceptをRegistryへ持ち込まずに済む。
- WASD等の具体的key layoutをEngineへhard-codeせずに済む。
- 将来keybindingをexternal configurationへ移してもCamera behaviorを変更せずに済む。

### Rejected Alternatives

- `flight_camera_t`自身がresource nameを所有する。
- Flight Camera Registryがactive / main Cameraを管理する。
- Flight Camera内部へWASD等の具体的key bindingをhard-codeする。
- Applicationがinternal `camera_t`を直接操作する。

### Consequences

- Flight Camera Registryがresource nameとFlight Cameraのownershipを持つ。
- ApplicationがRegistryから得るFlight Cameraはborrowとして扱う。
- active Camera IDはApplication stateとして管理する。
- key eventからFlight Camera commandへのmappingはApplication側で行う。
- keybinding external config化はCamera内部architectureを変更せず追加できる。

### Revisit Conditions

- active Camera selection自体をEngine subsystemとして共有する必要が生じた場合。
- Camera resource identityとは別のscene entity identityを導入する場合。
- input mappingを独立したEngine input subsystemへ移す場合。

### Related Documents

- `design_notes.md`

---

## Decision: TopologyごとのRender ResourceをRenderer resource ownership rootとする

**Status:** Superseded（target architecture。旧実装は移行完了まで存続）  
**Superseded by:** 2026-10-15「Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする」。その後、2026-10-19「Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する」で長寿命Owner構造を再改訂  
**Date:** 2026-09-12  
**Scope:** Renderer / Resource Ownership

### Decision

以下のRender Resourceを、mesh topologyごとの長寿命なownership rootとする。

- `line_mesh_render_resource`
- `lit_mesh_render_resource`
- `point_mesh_render_resource`
- `ui_mesh_render_resource`

各Render Resourceは、対応するShaderとGeometry Registryを所有する。

`ui_mesh_render_resource`は、加えてTexture Registryを所有する。

### Context

従来はApplication側からShader、Geometry Registry、Pipeline等が個別に見えており、lifetime、destroy order、resource operationの責務が分散していた。

### Rationale

- resource lifetimeをmesh topology単位で閉じる。
- ShaderとGeometry Registryの対応関係をownershipとして固定する。
- Application側がRenderer内部resourceを個別管理する必要をなくす。
- import / release / draw等のresource operationを同じownership rootへ集約する。
- 将来のRenderer Frontend導入時にも、下位resource ownershipを安定した単位として維持できる。

### Rejected Alternatives

- ShaderとRegistryをApplication側で個別所有する。
- Shader、Registry、Pipelineを一つの巨大なRenderer objectへ直接集約する。
- topology間でRender Resourceを相互参照させる。

### Consequences

- topologyごとに独立したRender Resourceが存在する。
- sibling Render Resource間に直接依存を持たせない。
- resource operationは原則として対応するRender Resourceを入口とする。

### Revisit Conditions

- mesh / material / render packet等の上位resource modelが完成し、ownership rootを再定義する明確な必要が生じた場合。
- topology単位のownershipが実際のlifetimeと一致しなくなった場合。

### Related Documents

- `validation_policy.md`
- `glce_coding_style.md`
- `design_notes.md`

---

## Decision: Backend ContextはRender Resourceがborrowする

**Status:** Accepted（Backend Contextの上位所有・下位Borrow原則を維持。Borrow元・対象は2026-10-19のRenderer再編Decisionで更新）  
**Date:** 2026-09-12  
**Scope:** Renderer / Backend Lifetime

### Decision

Renderer architectureでは、各Render Resourceと`renderer_backend_context`の関係をsystem-lifetime borrowとする。

Backend Contextは、各Render Resourceより長寿命な上位orchestratorが所有する。

Rendererの終了順序は以下とする。

```text
Render Resources deinitialize
        ↓
renderer_backend_deinitialize
```

borrowに関する一般contractは`glce_coding_style.md`を正本とする。

### Context

Render Resource内部のShader、Texture、Geometry operationはRenderer Backendを必要とするが、Backend Contextそのもののlifetimeは個々のRender Resourceより広い。

Renderer固有の設計として、Backend Contextを各operationの一時引数にするか、各Render Resourceへ所有させるか、長寿命dependencyとして関連付けるかを決める必要があった。

### Rationale

- Backend Contextをsystem-level resourceとして一元所有できる。
- 各operationごとにBackend Contextを引数として再指定する必要をなくせる。
- Render ResourceのAPIをresource ownership単位で完結させやすい。
- Renderer全体のlifetime topologyを単純に保てる。

### Rejected Alternatives

- 各Render ResourceがBackend Contextを所有する。
  - Backend Contextのsystem-level lifetimeと一致せず、所有が分散する。
- 各resource operationごとにBackend Contextを呼び出し側から渡す。
  - construction時に確立したRenderer dependencyを各operationで再指定する構造になる。
- Backend Contextをglobal singletonとして暗黙参照する。
  - dependencyがAPIとobject relationから見えなくなる。

### Consequences

- Rendererのlifetime orchestratorは、Backend ContextをRender Resourcesより長く保持する。
- Render Resourceの通常operationはBackend Contextの再指定を要求しない。
- Renderer Backendのlifetime変更は、Render Resource群との関係を含めて扱う。

### Revisit Conditions

- Renderer Backendを別processへ分離し、Contextの意味そのものが変わった場合。
- Backend accessがhandle / IPC endpoint等へ置き換わった場合。

### Related Documents

- `glce_coding_style.md`
- `design_notes.md`

---

## Decision: Resource Pipelineはstateless orchestrationとして維持する

**Status:** Accepted（Stateless / Temporary Transactionという基本方針を維持。Import専用の命名・配置・Release分離は2026-10-19のRenderer再編Decisionで更新）  
**Date:** 2026-09-12  
**Scope:** Renderer / Resource Pipeline

### Decision

Resource Pipelineはstatelessなoperation layerとして維持する。

PipelineはShader、Registry、Backend Context、Render Resourceを所有しない。

Render Resourceが所有するShader / Registry等をPipelineへ渡して処理させる。

Pipeline APIへRender Resourceそのものを渡す設計は採用しない。

### Context

Resource Pipelineは、load / create / GPU upload / registry register等を一連のoperationとして組み立てる役割を持つ。

ownershipまでPipelineへ持たせると、長寿命resource topologyと短命operation orchestrationが混在する。

### Rationale

- ownershipとoperationを分離する。
- Pipelineを状態なしの再利用可能な処理単位として維持する。
- Pipelineが上位ownership objectへ依存する逆転を避ける。
- Render Resourceがownership、Pipelineがprocedureという役割を明確にする。

### Rejected Alternatives

- PipelineがShader / Registryを保持する。
- PipelineがRender Resourceを引数として受け取り、その内部へアクセスする。
- Render ResourceへPipelineの全処理を直接埋め込む。

### Consequences

- Pipeline APIには処理に必要なresourceだけを明示的に渡す。
- Pipelineは長寿命stateを持たない。

### Revisit Conditions

- Pipeline自体に独立した長寿命stateが必要となった場合。
- resource import architectureが大きく変わり、現在のoperation boundaryが不自然になった場合。

### Related Documents

- `design_notes.md`

---

## Decision: 異なるGeometry topology間の変換は独立conversion moduleへ置く

**Status:** Accepted  
**Date:** 2026-09-12  
**Scope:** Geometry / Conversion

### Decision

異なるGeometry topology間、またはGeometryから独立primitiveへの変換処理は、独立したstateless conversion moduleへ置く。

現在のLit Mesh GeometryからAABBを生成する処理は`geometry_conversion`が担当する。

Lit Render ResourceからLine Render Resourceへの直接依存は作らない。

Lit Render Resourceは自身のGeometry IDを解決し、borrowしたCPU Geometryをconversion functionへ渡す。

### Context

Lit MeshからAABBを生成し、それをLine Meshとして描画する用途が発生した。

これをRender Resource間の直接依存で実現すると、sibling topology間の結合が発生する。

### Rationale

- topology間の直接依存を避ける。
- conversionそのものをresource ownershipから分離する。
- statelessな変換処理として単独テスト・再利用しやすくする。
- 「LitからAABBを得る」と「AABBをLine Geometryとしてimportする」を別責務にする。

### Rejected Alternatives

- `lit_mesh_render_resource`から`line_mesh_render_resource`を直接呼ぶ。
- Line Mesh固有moduleへLit Mesh変換処理を置く。
- Application側でLit Geometry内部表現を直接参照して変換する。

### Consequences

- topology間compositionは上位layerが行う。
- conversion moduleはownershipを持たない。
- source topologyのID解決は、そのIDを所有するRegistry / Render Resource側で行う。

### Revisit Conditions

- Geometry conversion群が大規模化し、より明確なconversion subsystemが必要になった場合。
- mesh-level変換やasset processing pipelineとして責務が再定義された場合。

### Related Documents

- `design_notes.md`
- `glce_coding_style.md`

---

## Decision: Application↔Engineの当面の論理boundaryをapplication.h/.cとする

**Status:** Accepted  
**Date:** 2026-09-12  
**Scope:** Application / Engine Architecture

### Decision

当面、`application.h/.c`をApplicationとEngineの正式な論理boundaryとする。

Application内部のprivate moduleは、このboundaryより内側の実装詳細として扱う。

新規または責務が未成熟な機能は、まずApplication内部へ実装してよい。

責務、contract、lifetime、API boundaryが成熟した後にEngineへ抽出する。

Application内部に一時的にEngine-likeなfacade / service / orchestration moduleが存在することを許容する。

これは最終layeringではなく、意図的なtransitional architectureとする。

### Context

新しい機能を最初からEngineへ配置すると、責務やcontractが固まる前にEngine APIとして固定される危険がある。

一方で、Application内部で試行し、成熟後にEngineへ降ろす方が責務境界を実装から観察しやすい。

### Rationale

- 未成熟な設計をEngine public architectureへ早期固定しない。
- Applicationを機能の育成場所として利用できる。
- 外部との正式boundaryは`application.h/.c`へ固定できる。
- 成熟した責務だけをEngineへ移す段階的なarchitecture evolutionを可能にする。

### Rejected Alternatives

- Application private moduleも含め、最初から厳密にApplication / Engineを分離する。
- 新規機能をすべて最初からEngine moduleとして設計する。
- Application内部moduleをそのまま最終architectureとして固定する。

### Consequences

- Application配下に一時的なEngine-like moduleが存在し得る。
- それ自体を即座にlayering violationとは扱わない。
- moduleが成熟した時点でEngineへ移すか、Application固有責務として残すかを再評価する。
- source reviewでは「現在の配置がtransitionalかfinalか」を区別する。

### Revisit Conditions

- Engine API boundaryが十分成熟し、新規機能を直接Engineへ設計できる段階になった場合。
- Application内部にEngine-like moduleが恒常的に蓄積し、育成場所としての役割を超えた場合。

### Related Documents

- `project_policy.md`
- `design_notes.md`
- `glce_coding_style.md`

---

## Decision: Application Frame Stateをframe-local coordination stateとする

**Status:** Partially Superseded（frame-local coordinationの基本方針は維持。Camera / Renderer間のdirty signal伝搬は2026-11-13にSample Robotで廃止）  
**Update (2026-11-13):** Frame StateをApplicationが所有し、framebuffer sizeやwindow resize等のApplication側coordinationを扱う方針は維持する。ただしSample RobotのCamera操作・View / Projection Matrix反映はScene内部へ移行したため、`projection_dirty` / `view_dirty`をApplication Frame State経由でRendererへ伝搬する従来の経路は、現行Sample Robotでは使用しない。両FieldがSourceに残っていることと、Frame Stateに置く設計上の必要性とは区別する。Frame StateのField削除・最終的な簡素化は後続のリファクタリングで検討する。

**Date:** 2026-09-13  
**Scope:** Application / Frame Coordination

### Decision

`application_frame_state_t`を、1 frame中に複数のApplication-side moduleが更新・参照するmutable coordination stateとする。

`app_state_t`がstorage / lifetime ownerとなる。

Frame Stateには、frameを跨いで保持するcurrent stateと、各frame開始時にresetするtransient stateを共存させてよい。

現時点では以下のように扱う。

```text
persistent / current state
    framebuffer_width
    framebuffer_height

transient / frame-local state
    window_resized
    projection_dirty
    view_dirty
```

各moduleは、自身が導出を担当するstateだけをFrame Stateへ反映する。

Frame Stateを受け取る`update` APIは、現在その値を変更していない場合でも、concept上producerになり得るmoduleではmutable accessを許容する。

### Context

Event、Camera、Renderer等のApplication-side module間で、raw eventそのものを再解釈して状態変化を推測すると、同じ意味の導出責務が複数moduleへ分散しやすい。

例えばRendererが`KEY_W`を見てCamera movementを推測するのではなく、CameraがEventを解釈した結果として`view_dirty`をFrame Stateへraiseし、Rendererはその結果を利用する方が責務を分離できる。

### Rationale

- raw eventとsubsystem semanticを分離する。
- subsystemが導出した結果をdownstream moduleへ明示的に伝播できる。
- module間のhidden dependencyを減らす。
- persistent stateとframe-local change signalを一つのframe coordination contractで扱える。
- 将来Renderer等がFrame Stateへ自身の結果を書き込む余地を維持する。

### Rejected Alternatives

- 各moduleがraw Event Viewを個別に解釈して同じ意味を重複導出する。
- Renderer等を常にFrame Stateのread-only consumerとして固定する。
- framebuffer size等のcurrent stateまで毎frame zero-clearする。

### Consequences

- `application_frame_state_begin_frame()`はpersistent fieldを保持し、transient fieldだけをresetする。
- producerは自身が担当するstateをFrame Stateへ書き込む。
- 同一frame内に複数producerが存在するboolean signalは、必要に応じてraise-only / OR semanticsを採用する。

### Revisit Conditions

- Frame Stateが単なるcoordination stateを超え、独立したEngine subsystemとして扱う必要が生じた場合。
- process isolation導入により、in-process mutable state sharing自体をmessage / snapshotへ置き換える場合。

### Related Documents

- `design_notes.md`

---

## Decision: Platform SystemはOS / Window System境界のSource Systemとする

**Status:** Accepted  
**Update (2026-11-19):** PlatformがOS / Window System由来のFactを収集・Normalizeし、Platform-owned Event Viewを公開する責務は維持する。一方、下記のEngine Event Systemへの統合を前提とした記述は2026-09-13時点の履歴であり、現行構成ではEvent IntegrationをApplicationが担当する。2026-11-19「Event Integration Architecture — Event Systemの撤去」を参照する。  
**Date:** 2026-09-13  
**Scope:** Platform / System Boundary

### Decision

Platform Systemを、単なるpure OS syscall wrapperではなく、**OS / Window Systemとの境界でexternal factsを収集し、backend-independentなPlatform-level factへnormalizeして公開するSource System**と定義する。

Platformは以下を担当する。

- OS / Window Systemからexternal factsを取得する。
- GLFW等のbackend固有表現をPlatform-level factへnormalizeする。
- consumerが取得できる形でPlatform-level factのstorage / publicationを管理する。
- Platform-owned backing storageをread-only viewとして上位へ公開する。
- Window creation / destruction、framebuffer size取得等、OS / Window System境界に属する操作を提供する。
- 必要に応じて`ring_queue`等の汎用`Containers` layerを内部実装として利用してよい。

Platformは以下を担当しない。

- Platform factをCamera command等のsubsystem-specific semanticへ解釈する。
- projection / view dirty等のEngine semanticを決定する。
- Renderer update policyを決定する。
- Application終了policyを決定する。
- Engine Event System固有のstorage / merge / ordering policyを所有する。

Platform backend内部でcallback等を利用すること自体は許容する。ただしcallbackはbackend implementation detailであり、Platform public contractとして上位moduleへcallback sinkを要求しない。

具体的なGLFW event collection方式は、独立Decision「GLFW Platformのevent collectionは同期pollingとsnapshot差分方式とする」を正本とする。

### Context

従来、Platformを「最下層のOS wrapper」と捉える考えと、「Window / input eventまで扱うSystem」と捉える考えが混在していた。

この曖昧さにより、Platformが`Containers` layerへ依存してよいか、event buffering / storageをどこが所有するか、PlatformとEvent Systemの境界をどこへ置くかが不明確になっていた。

実際のPlatformはWindow lifecycle、framebuffer、keyboard、mouse等のOS / Window System由来情報を扱うため、純粋なsyscall wrapperとして扱うより、**host environmentとの境界を閉じるSource System**として定義する方が実態と一致する。

### Rationale

- OS / Window System固有の差異をPlatform境界内へ閉じ込められる。
- Platformがexternal factの収集・normalization・publicationまで所有することで、上位moduleへbackend-specific callback contractを漏らさずに済む。
- `Containers`は上位domain semanticではなく汎用基盤であるため、Platformから内部利用してもlayeringを崩さない。
- 「Platformを薄く保つ」を、依存数や内部処理量を極端に減らすことではなく、**上位domain semantic / policyを持ち込まないこと**として定義できる。
- 将来別Platform backendを追加する際も、各backendは同じPlatform-level fact contractへnormalizeすればよい。
- Event Systemとの責務境界を「Platform factの生成」対「Engine eventへの統合」に分離できる。
- Platform内部のstorage mechanismを将来変更しても、上位のEvent System contractへ波及させずに済む。

### Rejected Alternatives

- Platformをpure syscall wrapperとして扱い、Window / input event collectionを別moduleへ完全分離する。
- PlatformからApplication / Event System callbackを直接呼び続ける。
- Event System所有の`ring_queue_t*`をPlatformへ渡して直接pushさせる。
- PlatformがCamera / Renderer / Application policyまで解釈する。
- Platformが汎用`Containers` layerへ依存すること自体を禁止する。
- 特定backendのcollection implementationをPlatform全体のpublic contractとして固定する。

### Consequences

- Platformは一定のstateとevent backing storageを所有し得る。
- Platform内部のcollection / buffering / storage implementationは上位へ公開しない。
- 上位consumerはPlatform-owned dataをread-only viewとして取得する。
- Platform Event ViewはPlatform Systemのpublic fact boundaryとなる。
- Platformの「薄さ」は、上位domain semanticを持たず、host environment boundaryへ責務を限定することで維持する。
- Event SystemはPlatformのbackend detailsやcontainer implementationを知らず、Platform-level factだけをconsumeする。

### Revisit Conditions

- Window / input handlingをPlatformから独立したSource Systemへ分離する明確な必要が生じた場合。
- Platform backendがOS / Window System以外のdomain semanticを恒常的に抱え始めた場合。
- process isolation等によりPlatform Event Viewがin-process viewではなくserialized boundaryへ置き換わる場合。

### Related Documents

- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: 外部event ingressはSource Event ViewからEngine Event Systemへ集約する

**Status:** Superseded（Engine Event Systemによる統合構造は廃止。Source Systemが自身のEvent Viewを公開する原則は維持）  
**Superseded by:** 2026-11-19「Event Integration Architecture — Event Systemの撤去」  
**Update (2026-11-19):** 統合対象のEvent Sourceの多くはApplication固有であるため、Event Integrationの責務をEngineではなくApplicationへ移した。`engine_event_view_t`および独立Engine Event Systemを前提とする以下の本文は、2026-09-13時点の設計履歴として残す。  
**Date:** 2026-09-13  
**Scope:** Platform / Event System / External Event Ingress

### Decision

GLCEへ外部から入るeventは、source systemごとに収集・normalizeし、read-onlyなSource Event Viewとして公開する。

最初のsourceとしてPlatform Systemは、OS / Window Systemから取得した情報をbackend-independentなPlatform-level factへnormalizeし、`platform_event_view_t`として公開する。

Engine Event SystemはSource Event Viewをconsumeし、Engine共通のevent spaceへnormalize / mergeして`engine_event_view_t`として公開する。

各subsystemは`engine_event_view_t`を自身のsemanticへ解釈し、必要に応じて自身のstateまたはFrame Stateを更新する。

基本flowは以下とする。

```text
OS / Window System
        ↓
Platform System
        ↓
const platform_event_view_t
        \
         \
future Network / IPC / Filesystem / Device source systems
        ↓
const source_event_view_t
         \
          ↓
    Engine Event System
          ↓
 const engine_event_view_t
          ↓
 Application / Engine Subsystems
          ↓
 subsystem state / Frame State
```

Platform Systemそのものの責務境界は、独立Decision「Platform SystemはOS / Window System境界のSource Systemとする」を正本とする。

### Context

従来はPlatformがApplication Eventのcallbackを呼び、Application Event側のsingleton stateへeventをpushする構造だった。

この方式では、PlatformとEvent Systemの間にcallback sink contractが必要となり、stateful化には`void* context`等のinstance recovery mechanismも必要になる。

一方、Source System側でexternal factsの収集とpublicationまで完結させ、read-only viewを公開すれば、public callback contractを不要にしつつSource Systemのstorage implementationを上位へ漏らさずに済む。

また将来Network、IPC、filesystem watcher、external device等が追加された場合も、Platformと同じSource System patternでEngine Event Systemへeventを供給できる。

現時点ではPlatformが唯一のSource Systemであるため、Platform event spaceとEngine event spaceはほぼ同一である。しかし、将来sourceが追加された場合、Engine event spaceは複数sourceを統合する上位のevent spaceとなる。

### Rationale

- Platform backend差をPlatform境界内で閉じる。
- public callback / hidden singleton / callback context依存を除去できる。
- Source Systemごとにcollection / buffering / overflow / coalescing policyを独立して持てる。
- Engine Event Systemを外部event ingressのnormalization / multiplexing boundaryとして固定できる。
- 現在Platform ViewとEngine Viewがほぼ同じでも、将来source追加時に責務境界を崩さず拡張できる。
- subsystem-specific semantic interpretationをEvent Systemへ持ち込まず、各subsystemに残せる。
- 将来のNetwork / IPC / process-isolated subsystemとの接続点を統一できる。
- Source SystemとEvent Systemを別ownership domainとすることで、source固有のstorage lifetimeをEngine-wide event lifetimeへ漏らさずに済む。

### Rejected Alternatives

- Platform public APIからApplication / Event System callbackを直接呼ぶ方式を維持する。
- callbackへEvent System instanceを戻すため`void* context`をpublic Platform contractへ追加する。
- Event System所有のstorageをSource Systemへ渡し、Source Systemから直接書き込ませる。
- PlatformがCamera / Renderer / Application semanticまで解釈する。
- Engine Event Systemが`KEY_W → MOVE_FORWARD`等のsubsystem-specific meaningまで決定する。
- Platformが唯一のsourceである現在だけを基準に、Platform Event ViewをそのままEngine全体のevent contractとして固定する。

### Consequences

- Platform Event Viewのbacking storageはPlatformが所有し、Event Systemはread-only viewとしてconsumeする。
- Engine Event Viewのbacking storageはEngine Event Systemが所有し、Application / Engine subsystemはread-only viewとしてconsumeする。
- View objectのaddressがproducer lifetime中安定していても、公開内容は次回のsuccessful updateによって更新され得る。
- consumerがeventを長期保存する必要がある場合は、自身のownership domainへcopyする。
- window close requestのdelivery guaranteeは、独立Decision「Window close requestは通常eventより強いdelivery guaranteeを持たせる」を正本とする。
- Platform Event型とEngine Event型はsemantic差が必要になった時点で分離する。単なる1:1 copyしか存在しない段階では、不要なpayload typeの二重化を強制しない。
- 現在は`window_event_t` / `keyboard_event_t` / `mouse_event_t`を共通payload typeとして利用する一方、Source ViewとEngine Viewのownership / abstraction boundaryは分離する。
- Application Event moduleは撤去し、ApplicationはEngine Event Viewを直接consumeする。

### Revisit Conditions

- External event sourceがすべて単一sourceへ恒久的に固定され、Engine Event Systemが純粋なpass-through layerであることが将来要件として確定した場合。
- process isolation導入によりSource Event Viewがin-process viewではなくserialized message boundaryへ置き換わる場合。
- event volume / latency requirementによりsnapshot / view方式が性能上不適切になった場合。

### Related Documents

- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: GLFW Platformのevent collectionは同期pollingとsnapshot差分方式とする

**Status:** Accepted  
**Update (2026-11-19):** GLFW Backendによる同期PollingとSnapshot差分方式は維持する。以下の旧Engine Event Systemへの言及は当時の接続構造を記録したものであり、現在はApplicationがPlatform Event Viewを直接利用する。  
**Date:** 2026-09-15  
**Scope:** Platform / GLFW / Event Collection

### Decision

GLFW Platform concreteでは、public callback transportではなく、`glfwPollEvents()`による同期pollingと`current / prev snapshot`差分によってPlatform eventを生成する。

通常frameの処理順序は概念的に以下とする。

```text
glfwPollEvents()
        ↓
collect current snapshot
        ↓
compare prev / current
        ↓
count events
        ↓
capacity preflight
        ↓
reset current event counts
        ↓
generate events
        ↓
commit prev = current
        ↓
refresh Platform Event View
        ↓
publish
```

window / keyboard / mouse eventはPlatform Backendが所有するfixed-capacity typed storageへ生成する。

event生成前に必要event数を算出し、capacityを超える場合は`LIMIT_EXCEEDED`を返す。

capacity failure時にはevent storage countや公開Viewとのrelationを壊さない。

### Context

GLFWはcallback APIを提供するため、Platform callbackからApplication / Event Systemへeventを直接通知する構造も可能である。

しかしその方式では、Platform public contractにcallback sinkやcontext recovery mechanismが入り込み、Source System自身のstorage ownershipが曖昧になる。

GLCEのApplication updateはframe単位で同期的に進むため、現在必要なのは「callbackが発生した瞬間に上位へpushすること」より、「そのframeで観測されたexternal state changeを安定したsnapshotとして上位へ公開すること」である。

### Rationale

- public callback contractを不要にできる。
- callback context / singleton recoveryを不要にできる。
- Platformが自身のevent storage ownershipを閉じられる。
- frame単位でexternal state transitionを扱いやすい。
- event生成前に必要event数を計数でき、capacity failureをtransactionalに扱える。
- Platform内部のcollection mechanismをEvent Systemへ漏らさずに済む。
- `prev / current`の比較という単純なmodelでWindow / keyboard / mouseのstate changeを統一的に扱える。

### Rejected Alternatives

- GLFW callbackからApplicationへ直接通知する。
- GLFW callbackからEngine Event Systemへ直接通知する。
- Platform public APIへcallback functionと`void* context`を導入する。
- Event System-owned queueをPlatformへ渡してcallbackから直接pushする。
- GLFW callbackをそのままEngine event transport contractとして採用する。

### Consequences

- Platform eventはcallback発生時刻そのものではなく、frame update時に観測されたstate transitionとして表現される。
- `prev`と`current`の間でpress → releaseが完結したtransitionは観測できない可能性がある。
- 現時点ではこのtradeoffを許容する。
- GLFWのsticky input等を利用して短時間入力の捕捉性を補助できる。
- 将来event ordering精度やhigh-frequency input requirementが高まった場合は、別のcollection mechanismを検討できる。
- snapshot差分方式はGLFW concreteのDecisionであり、Platform System全体のpublic contractではない。

### Revisit Conditions

- input sampling精度がframe snapshot方式では不足する場合。
- event timestamp / strict orderingがEngine contractとして必要になった場合。
- high-frequency device input等、状態snapshotでは情報を失うsourceをPlatformが扱うことになった場合。
- GLFW以外のbackendで異なるcollection mechanismの方が適切な場合。

### Related Documents

- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: Window close requestは通常eventより強いdelivery guaranteeを持たせる

**Status:** Accepted  
**Update (2026-11-19):** Window Closeの優先Delivery契約は維持する。独立Engine Event System撤去後はApplicationが`platform_event_view_t.window_close_requested`を直接参照する。以下のEngine Event View経由の記述は当時の履歴である。  
**Date:** 2026-09-15  
**Scope:** Platform / Window Event / Shutdown Signaling

### Decision

OS / Window Systemからwindow close requestを観測した場合、Platformは通常event生成よりclose deliveryを優先する。

close frameでは概念的に以下の処理を行う。

```text
close observed
    ↓
skip ordinary event generation
    ↓
clear ordinary event counts
    ↓
window_close_requested = true
    ↓
refresh Platform Event View
    ↓
publish SUCCESS
```

window close requestは`platform_result_t`ではなく、`platform_event_view_t.window_close_requested`というexternal factとして公開する。

Platform自身はApplication loopの終了を決定しない。

### Context

window closeはkeyboard / mouse等の通常eventと同じexternal factの一種ではあるが、Applicationが終了policyを判断するための重要なsignalでもある。

通常event生成と同じcapacity制約やerror pathにclose requestを載せると、keyboard event overflow等の無関係なrecoverable failureによってclose deliveryまで失われる可能性がある。

また、closeを`PLATFORM_WINDOW_CLOSE`のようなoperation resultとして表現すると、

```text
Platform operation success / failure
```

と、

```text
OSからclose requestを観測した
```

という異なる意味が混在する。

### Rationale

- Application termination判断に必要なclose factを、通常eventのcapacity failureから独立して届けられる。
- Platform operation resultとexternal close factを分離できる。
- Platformは「closeが要求された」というfactだけを提供し、終了policyはApplicationに残せる。
- close時に前frameのordinary event countをclearすることで、close frameで過去eventを再公開しない。
- close pathを失敗しない単純な処理へ限定することで、delivery guaranteeを明確化できる。

### Rejected Alternatives

- `PLATFORM_WINDOW_CLOSE`等のresult codeとしてcloseを通知する。
- close requestを通常window event storageへ入れ、他eventと同じcapacity制約を適用する。
- close requestを観測したPlatform自身がApplication終了を決定する。
- close frameでも通常event生成を続け、その途中errorをclose deliveryより優先する。

### Consequences

- close requestを観測したframeでは通常window / keyboard / mouse eventを新規生成しない。
- ordinary event countはclearされ、`window_close_requested = true`だけがそのframeのPlatform factとして公開される。
- close frameのPlatform updateは、close Viewを公開できる限り`SUCCESS`を返す。
- Event Systemはclose factをEngine Event Viewへ伝搬する。
- Applicationが`engine_event_view_t.window_close_requested`を解釈して終了policyへ反映する。
- close delivery guaranteeは「Applicationを必ず即時終了させる」という意味ではなく、「close factを通常event failureで失わない」という意味である。

### Revisit Conditions

- window close以外にも同等のnon-droppable / sticky signalが必要になった場合。
- Application shutdown protocolが複数stage化し、close factより強いshutdown event modelが必要になった場合。
- process isolationによりclose requestをserialized control messageとして扱う必要が生じた場合。

### Related Documents

- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: Build Configurationは手書きの`build_config.h`を唯一のcompile-time contractとする

**Status:** Accepted  
**Date:** 2026-09-17  
**Scope:** Build System / Compile-time Configuration

### Decision

GLCE binary全体へ適用されるBuild Configurationは、`config/build_config.h`へcompile-time macroとして直接記述する。

`build_config.h`をBuild Configurationの唯一のsource of truthとし、外部configuration file、generator、runtime configuration objectは設けない。

現時点でBuild Configurationが所有する項目は以下とする。

- Platform Backend
- Graphics API
- Memory Policy
- Memory Pool Size

Platform Backend、Graphics API、Memory Policyは、選択された値に対応するmacroを定義する。

Memory Pool Sizeはcompile-time numeric macroとして定義する。

例:

```c
#define GLCE_BUILD_PLATFORM_GLFW
#define GLCE_BUILD_GRAPHICS_API_GL33
#define GLCE_BUILD_MEMORY_POLICY_DESKTOP
#define GLCE_BUILD_MEMORY_POOL_SIZE (256ULL * 1024ULL * 1024ULL)
```

Build Configurationの各項目はoverrideを前提としない。

command line、environment variable、Makefile option等から同一設定を上書きする仕組みは設けない。

一時的に変更する可能性がある値、用途ごとに異なる値、runtimeで変更する値はBuild Configurationへ追加しない。

`build_config.h`には以下を明記する。

- 各configuration項目の意味
- 現在設定可能な値の一覧
- 各値を選択した場合の効果
- configuration上のconstraint

必要なconfigurationが未定義、複数選択、または不正な値である場合は、`#error`等を用いてcompile-timeにbuildを失敗させる。

Platform BackendおよびGraphics APIはruntime selectionを行わない。

従来Applicationが保持していた`app_build_config_t`、`selected_platform`、`selected_graphics_api`は廃止し、Platform SystemおよびRenderer Backend自身がBuild Configurationを参照してcompile-timeにconcrete implementationを決定する。

Memory PolicyについてもMemory System実装時に同じBuild Configurationを参照する。

`GLCE_BUILD_MEMORY_POLICY_DESKTOP` / `GLCE_BUILD_MEMORY_POLICY_EMBEDDED`はGLCE全体のbuild profileではなく、Memory Systemのbacking storage policyを表す。

### Context

従来はApplication内の`app_build_config_t`へPlatform BackendとGraphics APIを格納し、`application_create()`でGLFWおよびOpenGL 3.3をhard-codeしていた。

この構造では、本来binary全体で固定されるbuild-time policyがApplication runtime stateとして表現されていた。

Memory System再構築の設計では、Desktop環境とEmbedded環境でbacking storage取得方式を変更し、Memory Pool Sizeもbuild-timeに固定する必要が生じた。

当初は以下のような構造を検討した。

```text
build_config.conf
        ↓
Build Config Generator
        ↓
generated build_config.h / .c
        ↓
GLCE
```

さらに、generatorがMakefile向け設定とC向け設定の両方を生成する案、generatorをhost toolとしてbuildする案、Desktop / Embedded profileから複数policyをresolveする案、個別configurationをoverrideする案も検討した。

しかし、現時点で必要なconfigurationは少数であり、いずれもbinary全体で固定される強いbuild contractである。

generatorを導入すると以下の追加要素が必要になる。

- generator自身のsource / binary管理
- generatorをbuildするtiming
- configuration sourceとgenerated outputの同期管理
- host toolとtarget binaryのcompiler分離
- cross compile時のhost-side generator実行
- configuration file formatの定義
- generated fileのlifecycle管理

これらは現在のconfiguration項目を表現するためには過剰であると判断した。

また、profileやcommand lineから個別overrideを許可すると、`build_config.h`だけを見ても最終的なbinary contractを一意に判断できなくなる。

GLCEではBuild Configurationをdefault設定ではなく、そのbinary全体が無条件に信頼してよい固定contractとして扱う方針とした。

### Rationale

- Build Configurationのsource of truthを1ファイルへ限定できる。
- C preprocessorだけでcompile-time selectionとvalidationを完結できる。
- configuration fileとgenerated headerという二重表現を持たずに済む。
- generator toolchain、host tool build、generated artifact管理が不要になる。
- cross compile時にも追加のhost-side executableを必要としない。
- Git上でBuild Configurationの変更を直接確認できる。
- `build_config.h`を見れば、そのbinaryのPlatform、Graphics API、Memory Policy、Memory Pool Sizeを一意に判断できる。
- runtime stateへbuild policyを持ち込まずに済む。
- Applicationからbackend selection responsibilityを除去できる。
- configuration項目が少ない現状では、専用toolより直接的で理解しやすい。

### Rejected Alternatives

- runtimeの`build_config_t`を保持する。
  - compile-timeで固定されるpolicyをruntime stateとして扱う必要がない。
  - Application等のruntime orchestratorがbuild policyを所有することになる。
- `build_config.conf`等の専用configuration fileを設け、generatorからheaderを生成する。
  - source formatとC representationが二重化する。
  - generatorのbuild / execution / dependency managementが必要になる。
  - cross compileではgeneratorをhost executableとして別途buildする必要がある。
  - 現在のconfiguration数に対して複雑性が大きい。
- generatorから`.mk`と`.h/.c`を生成し、MakeとCの両方へconfigurationを配布する。
  - Build Configuration frameworkとしては拡張性が高いが、現状では過剰である。
- Desktop / Embedded等のprofileから複数policyのdefault値をresolveする。
  - profileとconcrete policyの関係が間接的になる。
  - Build Configurationを見ただけでbinary contractを判断しにくくなる。
- profile、command line、environment variable等から個別configuration overrideを許可する。
  - 同じ`build_config.h`でも外部条件によって最終設定が変化し、Build Configurationを信頼できなくなる。
  - overrideが必要になる可能性のある値はBuild Configurationへ含めない方針とする。

### Consequences

`config/build_config.h`はGLCE全体から参照されるcompile-time build contractとなる。

Platform SystemはBuild ConfigurationからPlatform Backendを決定する。

Renderer BackendはBuild ConfigurationからGraphics APIを決定する。

Memory SystemはBuild ConfigurationからMemory PolicyおよびMemory Pool Sizeを決定する。

Applicationはこれらのselectionを行わない。

そのため、以下のruntime selection情報は保持しない。

```text
app_build_config_t
selected_platform
selected_graphics_api
```

Build Configurationへ新しい項目を追加する場合は、以下を満たすか確認する。

```text
binary全体で一意に固定される
overrideを必要としない
runtimeで変更しない
build contractとして全moduleが信頼してよい
```

この条件を満たさない値は、各module / system固有のconfigurationとして扱う。

### Revisit Conditions

- Build Configuration項目が大幅に増え、手書きheaderの管理性が明確に悪化した場合。
- Platform / Graphics / Memory以外にも多数のbuild-time policyを組み合わせる必要が生じた場合。
- 複数target向けconfigurationを大量に維持する必要が生じた場合。
- build system自身がconfiguration内容を解析してsource selection等を行う必要が生じた場合。
- 手書きheaderよりgeneratorを導入した方が全体の複雑性を実際に低減できる状態になった場合。

その場合はBuild Configuration generatorの導入を再検討する。

### Related Documents

- `glce_coding_style.md`
- `design_notes.md`
- `glce_near_term_todo.md`
- `README.md`

---

## Decision: Free List AllocatorはMemory System配下のnon-opaque moduleとする

**Status:** Superseded  
**Date:** 2026-09-21  
**Scope:** Memory System / Free List Allocator / Module Boundary  
**Superseded by:** 2026-09-22「メモリ管理基盤を役割別Allocatorで構成し、engine/memory配下へ集約する」

### Decision

`free_list_allocator`はMemory Systemが所有する下位allocator moduleとし、Applicationレイヤーのmemory allocation / freeはMemory Systemを経由する。

`free_list_allocator_t`はopaque typeとせず、Memory System側で実体storageを保持できるcomplete typeとする。

このDecisionはFree List Allocator固有のbootstrapping requirementを記録するものであり、Engine-private headerの一般的な配置規則は`glce_coding_style.md`を正本とする。

Free List Allocator固有のbacking memory pool、alignment、block layout等の利用contractは、`free_list_allocator.h`のModule Boundary Contractを正本とする。

### Context

Memory System再構築では、CPU側のdynamic allocationをMemory Systemへ集約し、その内部allocatorとしてFree List Allocatorを使用する。

Free List Allocator自身をheap allocationで生成すると、そのheap allocationを提供するMemory Systemの起動前にFree List Allocatorが必要になるため、初期化順序が循環する。

一方、`free_list_allocator_t`をopaque typeにすると、caller側では型サイズが分からず、Memory System自身のallocation serviceが利用可能になる前に実体storageを保持しにくい。

また、ApplicationがFree List Allocatorを直接利用できる構造にすると、Memory Systemを経由しないallocation pathが生まれ、system-level memory management responsibilityが分散する。

### Rationale

- Memory System起動前にFree List Allocatorの実体を確保できる。
- Free List Allocator自身の生成にMemory Systemまたは別heap allocatorを要求せずに済む。
- Memory System初期化とallocator生成の循環依存を避けられる。
- Application側のmemory operation入口をMemory Systemへ一元化できる。
- Free List AllocatorのrepresentationをEngine内部へ留めたまま、bootstrappingに必要なcomplete typeを利用できる。

### Rejected Alternatives

- `free_list_allocator_t`をopaque typeとし、`free_list_allocator_create()`でheapから生成する。
  - Memory System起動前にallocator生成用heapが必要となり、初期化順序が循環する。
- `free_list_allocator_t`をopaque typeのままにし、callerが十分大きなraw storageを渡す。
  - type size / alignment contractを別APIや定数として公開する必要が生じ、現在の用途に対して複雑になる。
- Free List AllocatorをApplicationレイヤーへ直接公開する。
  - Memory Systemを迂回するallocation pathが生まれ、memory management responsibilityが分散する。
- Free List Allocator自体をglobal singletonとして直接利用する。
  - allocator implementationとsystem-level memory APIの責務が混在し、上位Memory Systemを置く意味が弱くなる。

### Consequences

- Memory SystemがFree List Allocatorのlifetimeを管理し、system-level memory management authorityとなる。
- ApplicationレイヤーはMemory System APIをmemory operationの入口として使用する。
- Free List Allocator固有のrepresentation変更は、Memory Systemとの内部boundaryで吸収する。

### Revisit Conditions

- Memory Systemより前に利用可能な専用bootstrap allocatorを導入し、Free List Allocator自身を動的生成できるようになった場合。
- opaque typeを維持したままcaller-side storageを安全かつ単純に提供できる共通mechanismを導入した場合。
- Memory SystemとFree List Allocatorの責務境界そのものを再設計する場合。
- Applicationレイヤーへ低レベルallocatorを直接公開する明確な必要が生じた場合。

### Related Documents

- `free_list_allocator.h`
- `glce_coding_style.md`
- `design_notes.md`
- `glce_near_term_todo.md`

## Decision: メモリ管理基盤を役割別Allocatorで構成し、engine/memory配下へ集約する

**Status:** Accepted  
**Update (2026-11-29):** 役割別Allocatorと独立Memory Domainの方針は維持する。General / Subsystem / Frame Allocatorは実装済みで、`engine/memory/cpu_allocators/`へ移動した。`low_level_allocators/`は維持し、GPU論理Range管理は`gpu_allocators/`へ分離した。以下のDirectory図、Frame Allocatorの導入予定およびOwnership例は当時の記録である。現行構造は2026-11-29「Memory DomainをCPU Allocator・GPU Allocator・Low-level Allocatorに分離する」および`memory_model.md`を参照する。  
**Date:** 2026-09-22
**Scope:** Memory Management / Allocator Architecture / Module Ownership / Directory Structure

### Decision

GLCEのメモリ管理基盤は、単一の`Memory System`によって全てのmemory management responsibilityを表現する構成を採用しない。

代わりに、用途とlifetimeが異なる上位Allocatorを、それぞれ独立したmoduleとして構成する。

現時点で想定する上位Allocatorは以下である。

```text
General Allocator
    process-wideな汎用動的allocation / freeを担当する。

Subsystem Allocator
    ApplicationおよびEngine subsystem等のsystem lifetime allocationを担当する。

Frame Allocator
    frame単位で破棄可能なtemporary allocationを担当する。
```

上位Allocatorは、それぞれの用途に適したlow-level allocatorを内部mechanismとして使用する。

```text
General Allocator
    ↓
Free List Allocator

Subsystem Allocator
    ↓
Linear Allocator

Frame Allocator
    ↓
Linear Allocator
```

Free List AllocatorおよびLinear Allocatorのように、allocation algorithmそのものを提供するmoduleは`engine/memory/low_level_allocators/`配下へ配置する。

上位Allocatorは`engine/memory/`配下に、それぞれ独立したmoduleとして配置する。

```text
engine/memory/
├── general_allocator/
├── subsystem_allocator/
├── frame_allocator/             // 導入時
└── low_level_allocators/
    ├── free_list_allocator/
    └── linear_allocator/
```

Memory関連moduleはPlatform SystemやEvent Systemのようなruntime subsystemではなく、Engine全体から利用される基盤的なmemory domainであるため、`engine/systems/`配下には配置しない。

Allocatorのlifetimeは、そのAllocatorを実際に使用するownerのlifetimeに従わせる。

想定ownershipは以下とする。

```text
process / entry
└── General Allocator

Application
└── Subsystem Allocator

Renderer Frontend
└── Frame Allocator
```

General Allocatorはprocess-wideな汎用allocation authorityとして扱う。

Subsystem AllocatorおよびFrame Allocatorはglobal singletonとはせず、それぞれを必要とするownerが保持する。

本Decision策定後、Subsystem Allocatorは実装済みとなった。Frame Allocatorは引き続き将来導入予定のarchitectureであり、本Decisionはその即時実装を要求しない。

### Context

従来の設計では、CPU-side memory managementを`Memory System`という単一のsystemとして扱い、その内部allocatorとしてFree List Allocatorを使用する方針としていた。

しかし、System lifetime用AllocatorやFrame lifetime用Allocatorまで含めて検討すると、memory managementには単一のlifetimeや単一のownerが存在しないことが明確になった。

例えば、

```text
General Allocator
    process lifetime

Subsystem Allocator
    Application lifetime

Frame Allocator
    Renderer / frame processing lifetime
```

のように、それぞれのAllocatorは異なるownerとlifetimeを持つ。

これらを一つの`Memory System` objectへ集約すると、Memory Systemは実際には複数Allocatorを束ねるcontainerまたはservice locatorとなり、それぞれのAllocatorの自然なownershipが不明瞭になる。

そのため、`Memory System`という上位objectを設けるのではなく、それぞれのmemory lifetimeとallocation semanticsを表すAllocatorを独立したmoduleとして扱う方針へ変更した。

### Memory moduleをsystems/配下から移動する理由

従来のMemory Systemは`engine/systems/`配下に配置していた。

しかし、Platform SystemやEvent System等は、Engine内部で一定のruntime responsibilityを担当するsubsystemである。

一方、memory allocationはそれらのsystem自身からも利用される、より基盤側のmechanismである。

概念的には、

```text
Application / Engine Systems
        ↓
Memory Management
        ↓
Allocation Mechanism
```

というdependencyになる。

そのためMemory関連moduleを`engine/systems/`配下へ配置すると、memory managementと、それを利用するruntime system群が同じ階層に並び、dependency directionをdirectory structureから読み取りにくくなる。

Memory関連moduleは独立した基盤domainとして、

```text
engine/memory/
```

配下へ集約する。

これにより、

```text
Application / Engine subsystem
        ↓
High-level Allocator
        ↓
Low-level Allocator
```

というdependency directionを明確にする。

### General Allocator

従来`Memory System`として設計していた機能のうち、process-wideな汎用動的allocation / free、backing memory pool管理、memory tag別accountingをGeneral Allocatorの責務とする。

General AllocatorはFree List Allocatorを内部allocation mechanismとして使用する。

Build Configurationで指定する、

```text
GLCE_BUILD_MEMORY_POLICY_DESKTOP
GLCE_BUILD_MEMORY_POLICY_EMBEDDED
GLCE_BUILD_MEMORY_POOL_SIZE
```

はGeneral Allocatorのbacking storage構成に使用する。

ただし、これらはGeneral Allocator固有のAPI policyではなくGLCE全体のMemory Policyを表すため、`MEMORY_POLICY`という名称を維持する。

### Subsystem AllocatorとGeneral Allocatorのstorage dependency

Subsystem Allocatorのallocator objectおよびbacking memory poolはGeneral Allocatorから確保する。

概念的なdependencyは以下となる。

```text
General Allocator
        ↑
        │ object / backing storage
        │
Subsystem Allocator
        │
        └──> Linear Allocator
              allocation mechanism
```

Subsystem AllocatorはGeneral Allocatorから取得したallocator objectとbacking memory poolを所有する。

Linear AllocatorはSubsystem Allocatorが所有するbacking memory poolを管理するlow-level allocation mechanismであり、そのstorage自体は所有しない。

#### General Allocator dependencyを外す案

Subsystem Allocator設計時には、General Allocatorへのdependencyを持たせず、Subsystem Allocator用memory domainを独立させる案を検討した。

独立storageを使用すれば、概念的には以下の構成にできる。

```text
General memory domain
    General Allocator
        ↓
    Free List Allocator

Subsystem memory domain
    Subsystem Allocator
        ↓
    Linear Allocator
        ↓
    dedicated backing pool
```

この構造ではGeneral AllocatorとSubsystem Allocatorが同一backing storageを共有しないため、一方のmemory domainで発生した問題が他方へ直接影響する範囲を狭められる。

また、Subsystem lifetime用memory capacityをGeneral Allocatorのcapacityから独立して設定できるため、process-wide dynamic memoryとsubsystem lifetime memoryを物理的にも別resourceとして管理できる。Embedded環境ではSubsystem Allocator専用のstatic storageを与える構成も可能になる。

したがって、fault isolation、resource isolation、memory domain separationだけを比較すれば、General Allocatorからstorageを取得しない構造の方が強い。

一方、General Allocatorからstorageを取得する構造では、次のlifecycle dependencyが生じる。

```text
General Allocator create
        ↓
Subsystem Allocator create
        ↓
Subsystem Allocator lifetime
        ↓
Subsystem Allocator destroy
        ↓
General Allocator destroy
```

Subsystem Allocatorの生成から破棄までGeneral Allocatorが利用可能である必要があり、Subsystem Allocatorのstorage capacityもGeneral Allocatorのmemory poolを消費する。

このため、General Allocator dependencyそのものにはmemory architecture上のfault isolationやresource isolationを強める利点はない。

#### External storageをcallerから渡す案

General Allocator dependencyを解消する方法として、Subsystem Allocatorへallocator object storageまたはbacking memory poolを外部から渡す方式も検討した。

```text
Application
    ↓ storage
Subsystem Allocator
    ↓
Linear Allocator
```

この方式ではSubsystem Allocator自身はGeneral Allocatorを知らずに済む一方、「Subsystem Allocator用storageをどこから取得するか」というpolicyがcaller側へ移動する。

Applicationは、storageの取得元、backing pool size、storage lifetime、release order、Desktop / Embeddedごとのstorage供給方法等を認識する必要がある。

ApplicationがそのstorageをGeneral Allocatorから取得するのであれば、General Allocatorへの実質的なdependencyが上位へ移動するだけである。

Subsystem Allocator専用static pool等を用意する場合は、専用のstorage policy、Build Configuration、およびlifetime管理を新しく設計する必要がある。

これはmemory domain separationとしては強い構造になるが、現時点のSubsystem Allocatorを成立させるためには必要ない責務まで追加することになる。

#### Storage provider abstractionを導入する案

Subsystem AllocatorがGeneral Allocatorそのものへ依存せず、抽象化されたstorage providerまたはallocator interfaceからstorageを取得する方式も候補となる。

しかし現時点ではstorage providerを差し替える具体的なuse caseが存在せず、

```text
Subsystem Allocator
    ↓
generic storage provider interface
    ↓
General Allocator
```

というindirectionを追加しても、実際にはGeneral Allocatorしか使用しない。

将来の差し替え可能性だけを目的としてこのabstractionを導入する方針は採用しない。

#### Final Decision

現時点では、Subsystem Allocatorのallocator objectおよびbacking memory poolをGeneral Allocatorから取得する。

この判断は、General Allocator dependencyの方がmemory isolation上優れているためではない。

独立memory domainの方がfault isolationおよびresource isolationの観点では強いが、それを実現するためにはexternal storage contract、dedicated storage policy、Build Configuration、caller-side lifetime management、またはstorage provider abstraction等を追加する必要がある。

現在のSubsystem Allocatorではそこまでの分離を要求する具体的なuse caseがなく、General Allocatorを既存のprocess-wide storage providerとして使用する方が、追加architectureを持ち込まずに現在のlifetime modelを成立させられる。

したがって現在は、

```text
General Allocator
    storage authority

Subsystem Allocator
    subsystem-lifetime ownership / logical accounting

Linear Allocator
    linear allocation mechanism
```

という責務分離を採用する。

General AllocatorはSubsystem Allocatorのallocation semanticsやlogical accountingを所有しない。

Subsystem AllocatorもGeneral Allocatorのallocation mechanismを再定義せず、General Allocatorをallocator objectおよびbacking storageの供給元として利用する。

将来、memory domain間のfault isolation、dedicated memory capacity、Embedded向けphysical separation等が具体的なrequirementとなった場合は、Subsystem Allocatorのstorage sourceをGeneral Allocatorから分離することを再検討する。

### Low-level Allocator

Free List AllocatorおよびLinear Allocatorは、memory lifetimeや用途などの上位semanticを持たないallocation mechanismとして扱う。

low-level allocatorは以下のような情報を自身の責務として持たない。

```text
memory tag
Application / Renderer等のowner semantic
system lifetime / frame lifetimeという用途分類
process-wide policy
```

これらのsemanticは上位Allocatorまたはそのownerが管理する。

Free List Allocatorは任意順序のallocate / freeを行うためのmechanismを提供する。

Linear Allocatorはlinear allocation mechanismを提供する。

どのlifetimeのためにそれらを使用するかはlow-level allocator自身では決定しない。

### Memory Tag

`memory_tag`はlow-level allocatorのallocation mechanism semanticには含めず、そのtag分類を必要とする上位Allocatorのpolicy / accounting情報として扱う。

General AllocatorはGeneral Allocator固有のmemory tag domainを持ち、Subsystem AllocatorはSubsystem Allocator固有のmemory tag domainを持つ。両者のtag型や分類をMemory domain全体の共通conceptとして統合することは要求しない。

Free List AllocatorおよびLinear Allocatorはmemory tagを認識しない。

Free List Allocatorはallocation size、block size、block state、block linkage等、自身のallocation mechanismを成立させるために必要なmetadataのみを管理する。

General Allocatorはallocation時に自身のmemory tagを受け取り、tag別使用量を更新する。

free時にもcallerからmemory tagを受け取るcontractとし、Free List Allocatorへmemory tagを保存するためだけのmetadataは追加しない。

allocate時とfree時に同一tagを指定することはGeneral Allocator APIのcontractとする。

Subsystem Allocatorもcallerが要求したlogical allocation sizeを自身のmemory tag別にaccountingするが、そのtag semanticをLinear Allocatorへ流入させない。

#### memory_tag配置とdependencyの問題

従来はFree List Allocatorの各allocation metadataにmemory tagを保持していた。

しかし、Memory SystemをGeneral Allocatorとlow-level allocatorへ分離したことで、memory tagをどのmoduleへ所属させるべきかを改めて検討する必要が生じた。

memory tagが表しているのは、

```text
SYSTEM
STRING
RING_QUEUE
RENDERER
FILE_IO
CAMERA
TEXTURE
GEOMETRY
...
```

のような、allocation mechanismそのものではなく、「何の用途でmemoryを使用しているか」をGeneral Allocatorが集計・reportするためのsemanticである。

したがって、このGeneral Allocator用memory tagの自然なownerはGeneral Allocatorである。

ここでmemory tag型をGeneral Allocator側へ配置したまま、Free List Allocatorがmemory tagをblock metadataとして保持すると、dependencyは以下になる。

```text
General Allocator
    ↓
Free List Allocator
    ↓
General Allocator側のmemory tag型
```

General Allocatorはallocation mechanismとしてFree List Allocatorへ依存する一方、Free List AllocatorもGeneral Allocator側の型へ依存する。

結果として、

```text
General Allocator
        ↓
Free List Allocator
        ↓
General Allocator
```

という循環dependencyが生じる。

これは今回採用した、

```text
High-level Allocator
        ↓
Low-level Allocator
```

という一方向dependencyと矛盾する。

low-level allocatorが上位allocator固有のpolicy typeを参照する構造も、責務の方向として適切ではない。

#### memory_tagを共通moduleへ分離する案

循環dependencyを避ける方法として、`memory_tag`をGeneral Allocatorから切り離し、

```text
engine/memory/memory_tag.h
```

等の独立した共通moduleへ配置する案も検討した。

この場合、

```text
General Allocator ───┐
                     ├──> Memory Tag
Free List Allocator ─┘
```

となるため、直接的な循環dependencyは発生しない。

しかし、この構成では当時検討していたGeneral Allocatorのaccounting policyとして必要なsemanticを、Memory domain全体の共通conceptへ昇格させることになる。

Free List Allocatorにとって、

```text
MEMORY_TAG_TEXTURE
MEMORY_TAG_CAMERA
MEMORY_TAG_RENDERER
```

等の分類は、first-fit search、split、allocate、free、coalesce等のallocation algorithmを実行するためには必要ない。

Linear Allocatorや将来追加される他のlow-level allocatorについても同様である。

つまり、memory tagを共通module化することは循環dependency自体は解消するものの、General Allocator用のtag policyを下位memory architecture全体へ広げることになる。

そのため、循環dependencyを共通module化によって回避するのではなく、そもそもFree List Allocatorからmemory tag dependencyを除去する方針を採用した。

#### Free List Allocatorが保持すべきmetadata

Free List Allocatorがallocation mechanismを成立させるために必要なのは、例えば以下である。

```text
block_size
allocation_size
block_state
prev / next
```

これらはblockのallocation、free、split、coalesce、first-fit search等に直接使用される。

一方memory tagは、これらの処理には使用しない。

したがってmemory tagはFree List Allocatorのmechanism invariantには含まれず、block metadataとして保持する必然性がない。

General Allocatorのtag別accountingは、

```text
allocate:

caller
  │ size + tag
  ▼
General Allocator
  │ size
  ▼
Free List Allocator
```

および、

```text
free:

caller
  │ ptr + tag
  ▼
General Allocator
  │
  ├── Free List Allocatorからallocation sizeを取得
  │
  └── tag別accountingを減算
```

という構造で成立する。

このため、tag別accountingを実現するためだけにFree List Allocatorへmemory tagを保存する必要はない。

#### Memory Tagに関するDecision

memory tagは、それを使用するhigh-level Allocator自身のpolicy / accounting semanticとして、そのAllocator側に配置する。

```text
General Allocator
    ├── General固有memory tag
    ├── tag別accounting
    │
    └──> Free List Allocator
            └── memory tagを認識しない

Subsystem Allocator
    ├── Subsystem固有memory tag
    ├── tag別logical accounting
    │
    └──> Linear Allocator
            └── memory tagを認識しない
```

これにより、

```text
High-level Allocator
        ↓
Low-level Allocator
```

という一方向dependencyを維持する。

上位Allocator固有のaccounting semanticをlow-level allocatorへ流入させず、Free List AllocatorとLinear Allocatorをallocation mechanismとして独立させる。

### Ownership

Allocatorは、そのmemory lifetimeを管理する自然なownerが保持する。

General Allocatorはprocess-wideなresourceであるため、process lifetimeに属する。

Subsystem AllocatorはApplicationおよびApplication配下のsubsystem lifetimeを管理するため、Applicationが所有する。

Frame Allocatorはframe processing lifetimeを管理するため、将来的にframe lifecycleを担当するRenderer Frontend等が所有する。

この構造により、

```text
owner lifetime
    =
allocator lifetime
    =
allocatorが管理するmemory lifetime
```

をできるだけ一致させる。

### Rationale

Memory managementを用途別Allocatorへ分解することで、それぞれのlifetime、ownership、allocation strategyを独立して決定できる。

General AllocatorはFree List Allocatorを使用して任意順序のallocate / freeを提供する。

Subsystem AllocatorおよびFrame AllocatorはLinear Allocatorを利用し、それぞれのlifetimeに適したallocation modelを構築できる。

上位Allocatorがlow-level allocatorを組み合わせる構造にすることで、low-level allocatorはallocation algorithmそのものへ責務を限定できる。

また、Allocatorを実際のownerが保持することで、memory resourceのlifetimeとsoftware objectのlifetimeを一致させやすくなる。

`engine/memory`を独立domainとすることで、runtime systemとmemory founda

---

## Decision: Runtime StatusとValidation Reportを分離し、diagnostic policyをApplicationに配置する

**Status:** Accepted  
**Update (2026-12-11):** Diagnostic Input Policyとsystem-wide reportの統括はApplicationに維持する。一方、Renderer固有のStatus集約・整形・表示はRenderer Frontendに委譲する。Presentation責務をApplicationへ一律に集約する以下の記述は、この範囲について末尾の2026-12-11 Decisionで更新する。
**Update (2026-11-19):** Runtime StatusとValidationの分離、およびDiagnostic Input PolicyをApplicationが所有する原則は維持する。現行Application DiagnosticsはPlatform Event Viewを使用し、独立Engine Event Systemを経由しない。以下のEvent System経由の図と説明は2026-09-26時点の履歴である。  
**Date:** 2026-09-26  
**Scope:** Diagnostics / Validation / Application / Event System

### Decision

GLCEのruntime diagnosticsは、Runtime Status ReportとValidation Reportを異なるresponsibilityとして扱う。

```text
Runtime Status Report
    現在のruntime stateを観測する

Validation Report
    現在のstateがcontract上validであるかを診断する
```

Runtime Status Reportはmemory usage、resource usage、subsystem state等のruntime informationを提示するためのものであり、validation resultを表すものではない。

Validation Reportは各moduleのvalidatorを明示的に実行し、対象stateのintegrityを診断する。

このため、runtime statusを表すstatus structureへvalidation resultを組み込まない。

また、diagnostic operationを起動するためのinput policyはEngine Event SystemではなくApplication側へ配置する。

```text
Platform
    ↓
Engine Event System
    ↓ event fact
Application Diagnostics
    ↓ Application policy
application_frame_state
    ↓
Runtime Status / Validation request
```

Engine Event Systemはkey input等の外部情報をEngine eventとして提供する責務までとし、「どのkeyがRuntime Status ReportまたはValidation Reportを要求するか」という意味を持たない。

Application側の`application_diagnostics` moduleがdiagnostic key bindingを解釈し、frame単位のdiagnostic requestへ変換する。

`application_diagnostics`自身はdiagnostic requestのためのpersistent runtime stateを所有しない。

Engine Event Systemからkey transition eventが提供されるため、Application DiagnosticsはconfigとEngine Event Viewから現在frameのrequestを生成するstateless moduleとして構成する。

reportのorchestrationおよびpresentationもApplication側diagnosticsのresponsibilityとする。Engine側moduleは自身のstate取得APIおよびvalidatorを提供し、system-wide reportのpresentation policyを持たない。

### Context

runtime diagnosticsの導入にあたり、status取得とvalidationを同じreport modelへ統合するか、Engine Event System自身にF1 / F2等のdiagnostic semanticsを持たせるか、Application Diagnosticsをstatefulなsubsystemとして構成するかを検討した。

しかし、Runtime Status ReportとValidation Reportでは目的が異なる。

Runtime Status Reportは「現在どのようなstateにあるか」を観測するものであるのに対し、Validation Reportは「そのstateがcontract上validか」を検査する。

また、public API内部で行われるautomatic validationはoperation safetyやstable state確認のためのものであり、Runtime Status Reportのpresentation semanticとは異なる。

key bindingについても、Engine Event Systemが知るべき事実はkey eventそのものであり、そのkeyへApplication固有のdiagnostic actionを割り当てることはApplication policyである。

さらに、Engine Event Systemがkey transitionをeventとして提供するため、Application Diagnostics側でheld stateやprevious key stateを重複して保持する必要はない。

### Rationale

- runtime stateの観測とcontract integrityの検査を独立して拡張できる。
- status structureへvalidation semanticsを混在させずに済む。
- automatic validationと明示的diagnostic validationを別の責務として扱える。
- Engine Event SystemをApplication固有のF1 / F2 semanticsから独立させられる。
- diagnostic key bindingをApplication policyとして変更できる。
- Application Diagnosticsがpersistent stateを持たず、lifecycle管理を必要としない。
- Engine moduleをdata / validation providerとして保ち、system-wide presentation responsibilityをApplicationへ集約できる。

### Rejected Alternatives

- Runtime Statusへ`is_valid`等のvalidation resultを含める。
  - status取得とintegrity diagnosisの責務が混在する。
  - validation depthや実行時点を単一のstatus fieldでは表現しにくい。

- Engine Event SystemへRuntime Status / Validation Reportのkey bindingを持たせる。
  - Engine側へApplication固有のdiagnostic policyが流入する。

- Application Diagnosticsをstateful objectとして生成し、previous key state等を保持する。
  - Engine Event Systemがすでにkey transitionを提供するため、同じinput stateを重複して管理することになる。

- 各Engine moduleが自身のreport formattingまで担当する。
  - system-wide reportのpresentation policyがEngine各所へ分散する。

### Consequences

- Runtime Status ReportとValidation Reportは独立したdiagnostic pathとして発展させる。
- system-wide diagnostic orchestrationはApplication側に配置する。
- Engine moduleは必要に応じてstatus queryとvalidatorを提供する。
- Application Diagnosticsはdiagnostic request解釈とreport orchestrationを担当する。
- diagnostic key bindingはApplication configurationとして扱う。
- Validation Reportのstructured representationおよびsystem-wide validationの具体的な実行方式は別途設計する。

### Related Documents

- `validation_policy.md`
- `design_notes.md`
- `application/diagnostics/application_diagnostics.h`
- `application/diagnostics/application_diagnostics.c`
- `application/event/application_frame_state.h`

---

## Decision: Linear Allocatorはper-allocation metadataを持たないbump allocatorとする

**Status:** Accepted  
**Date:** 2026-09-27  
**Scope:** Memory / Linear Allocator / Allocation Tracking / Rollback

### Decision

Linear Allocatorは、allocationごとのmetadataを保持しないbump allocatorとして構成する。

allocator自身が保持する主要stateは、概念的に以下だけとする。

```text
memory_pool
capacity
head_ptr
```

allocationは、callerが要求したsizeを`alignof(max_align_t)`へ切り上げ、現在の`head_ptr`から連続領域を返した後、消費した物理size分だけ`head_ptr`を前進させる。

```text
required_size
    ↓ align_up(max_align_t)
block_size
    ↓ capacity check
return current head
    ↓
head += block_size
```

Linear Allocatorは、次のper-allocation informationを保持しない。

```text
allocation_size
block_size metadata
block_state
allocation identity
allocation generation
allocation chain
```

individual freeは提供しない。

過去のallocator positionへ戻す機能は、per-allocation metadataではなくcaller-ownedなrollback pointで実現する。

rollback pointは`memory_pool`から`head_ptr`までのbyte offsetをsnapshotとして保持する。

```text
rollback point
    offset = head_ptr - memory_pool
```

rollback時は、現在の使用range内にありalignment requirementを満たすoffsetであることを確認した上で、`head_ptr`を`memory_pool + offset`へ戻す。

pointer queryについては、allocation identityを判定するAPIではなく、現在使用中のmemory rangeへのmembershipだけを判定する。

```text
linear_allocator_ptr_is_in_use_range(ptr)
    true  : memory_pool <= ptr < head_ptr
    false : 上記以外
```

このqueryは、pointerがallocation payloadの先頭であること、特定allocationに属すること、またはrollback / reset前のhistorical allocation identityと一致することを保証しない。

### Context

Linear Allocatorが提供するpointer validity informationを上位validationで利用することを検討する中で、allocation単位のlivenessやallocation boundaryをより厳密に判定できるよう、per-allocation metadataを追加する案を検討した。

候補として、以下を検討した。

```text
allocation_size
block_size
block_state
terminal / sentinel header
```

また、memory poolの先頭からmetadata chainを辿ることでcanonical validation、`ptr_is_alive`相当のquery、rollback boundary validation等を強化する案も検討した。

しかし、metadataを増やすほどLinear Allocatorは個々のallocationを認識するallocatorへ近づく。

特にblock stateやallocation chainを持たせると、reset / rollback時のstate更新、metadata consistency、canonical traversal等の追加責務が生じる。

これはLinear Allocatorが持つ、

```text
allocation = headを前進させる
reset      = headを先頭へ戻す
rollback   = headを過去位置へ戻す
```

という単純なallocation modelを弱める。

GLCEにはすでに、個々のblockを認識し、allocation / free / split / coalesceを管理するFree List Allocatorが存在する。

Linear Allocatorへ同種のmetadata responsibilityを追加するより、個別allocation trackingが必要なdomainではFree List Allocatorを使用し、Linear Allocatorはbump allocationの単純性を維持する方がallocator間の責務分離が明確であると判断した。

### Rationale

- Linear Allocatorのallocation hot pathを、alignment計算、capacity確認、head更新という単純な処理に維持できる。
- per-allocation metadata write、metadata traversal、state maintenanceを不要にできる。
- resetを`head_ptr = memory_pool`というO(1) operationとして維持できる。
- rollbackもoffset snapshotからのhead復元だけで実現でき、allocation historyをallocator内部へ保持する必要がない。
- Linear Allocatorがindividual allocation identityを管理しないことを明確にできる。
- exact allocation trackingを行うFree List Allocatorとの役割差が明確になる。
- validation強化だけを目的としてallocation mechanism自体を複雑化することを避けられる。
- allocation identityを完全に追跡できない制約を、`ptr_is_in_use_range`というAPI semanticsへ明示できる。

### Rejected Alternatives

- `allocation_size`を各allocationのmetadataとして保持する。
  - requested sizeは取得できるが、次のblock位置を求めるにはlayout再計算が必要となる。
  - Linear Allocator自身のallocation algorithmにはrequested sizeの永続保持を必要としない。

- `block_size`を各allocationのmetadataとして保持する。
  - metadata chain traversalは容易になるが、allocationごとのheader writeとstorage overheadが発生する。
  - 主な利益がvalidation / diagnosticsであり、bump allocation mechanism自体には必要ない。

- `block_state`を保持する。
  - individual freeを持たないLinear Allocatorでは通常stateがほぼALLOCATEDのみとなる。
  - reset / rollback後の旧block stateを正確に維持しようとすると、O(1) operationという特徴を崩す。

- `head_ptr`位置へsentinel metadataを常設する。
  - end boundaryの冗長表現としてcorruption detectionを強化できるが、次sentinelのstorage reservationと追加writeが必要になる。
  - canonical validationのためだけにallocation layoutへmetadataを導入する理由としては過剰と判断した。

- stale pointer / allocation-start / interior pointerをLinear Allocator自身で厳密に判定する。
  - allocation historyまたはper-allocation metadataが必要となり、Linear Allocatorの責務がFree List Allocatorへ近づく。

### Consequences

- Linear Allocatorのcanonical validatorはallocator root stateを中心に検証し、allocation chain traversalは行わない。
- `linear_allocator_ptr_is_in_use_range()`はrange membershipのみを提供する。
- interior pointerやalignment padding内のaddressも、`[memory_pool, head_ptr)`内であればin-use rangeとして扱われる。
- rollback / reset後に同一addressが再利用された場合、historical pointer identityを区別しない。
- rollback pointのgenerationやallocation historyはallocator内部では追跡しない。
- Subsystem Allocatorや将来のFrame Allocatorがより強いlogical accountingやrollback semanticsを必要とする場合、それらは上位Allocator側のresponsibilityとして構築する。
- owned pointer validationでは、すべてのallocator domainへ同一のallocation-level guaranteeを要求せず、そのpointerを管理するallocatorが提供可能なinformationを使用する。

### Revisit Conditions

- Linear Allocatorを利用する実際のuse caseで、range membershipでは不足し、allocation identityの厳密な追跡が必須となった場合。
- measured performance / memory overheadを許容してでもper-allocation diagnosticsを常時保持する明確な要件が生じた場合。
- rollback pointにgeneration validation等が必要となり、caller-owned offset snapshotだけではAPI safety requirementを満たせなくなった場合。
- Linear Allocatorとは別に、allocation trackingを持つarena / region allocatorを導入する方が適切な要件が生じた場合。

### Related Documents

- `design_notes.md`
- `validation_policy.md`
- `glce_near_term_todo.md`

---

## Decision: `engine/memory`をallocation-level validationのtrust rootとする

**Status:** Accepted  
**Date:** 2026-09-28  
**Scope:** Memory / Validation / Trust Boundary / Allocation Authority

### Decision

GLCE内部では、`engine/memory`をallocation-level validationのtrust rootとする。

上位moduleのvalidatorは、対象pointerを管理するMemory moduleが提供するallocation query結果をauthorityとして扱い、そのqueryを成立させているallocator metadataのvalidityを再帰的に検証しない。

`engine/memory`内部では、各low-level allocatorが自身の管理するmemory poolについてallocation stateのauthorityを持つ。

```text
engine/memory
    allocation-level validation trust root

    General Allocator
        ↓
    Free List Allocator
        per-allocation state authority

    Subsystem Allocator
        ↓
    Linear Allocator
        current in-use range authority
```

Free List Allocatorはallocation mechanismとしてper-block metadataを保持するため、current allocationのpayload先頭やallocation size等のallocation-level informationを提供できる。

Linear Allocatorはper-allocation metadataを保持しないため、allocation identityではなく`[memory_pool, head_ptr)`というcurrent in-use rangeをauthorityとして提供する。

上位validatorは、管理Allocatorが提供していないallocation identity、allocation boundary、historical liveness等を独自に仮定しない。

Memory基盤自身のvalidatorは、allocator metadataが完全に無傷であることを別のallocation authorityによって証明しない。既知のbacking memory range、capacity、physical layout、および局所metadata間の整合性から検出可能なcorruptionを検査する。

このtrust rootはGLCE software architecture内部のvalidation停止点であり、OS、libc、linker、virtual memory、MMU、hardware等を含むsystem全体の完全性を保証するものではない。

### Context

owned raw pointerのvalidationを強化する際、allocator metadataそのものがcorruptionしている可能性をどこまで検証するかが問題となった。

allocator metadataを検証するために別のallocatorへ問い合わせ、そのallocator metadataをさらに別のallocatorで検証する構造を要求すると、allocation validityの証明は再帰的に下位へ続き、GLCE内部だけでは停止点を定義できない。

```text
upper object validator
    ↓
allocator metadata validator
    ↓
そのmetadataを保持するmemoryのvalidator
    ↓
さらにそのmetadataのvalidator
    ↓
...
```

どこかでroot assumptionを受け入れなければならない。

GLCEではMemory基盤がallocation、ownership、backing range、allocator-specific metadataを管理しており、上位moduleから見たallocation validityの自然なauthorityでもある。このため、trust boundaryを個別の`free_list_allocator`や`linear_allocator`ではなくMemory domain全体である`engine/memory`に置くこととした。

### Rationale

- allocation validityの再帰的な自己証明を要求せず、validation architectureの停止点を明確にできる。
- 上位moduleがlow-level allocator representationへ依存せず、Memory moduleの公開queryをauthorityとして使用できる。
- Free List AllocatorとLinear Allocatorの異なるallocation semanticsを維持したまま、それぞれが提供可能なvalidation capabilityを利用できる。
- 将来low-level allocator implementationを変更しても、上位moduleから見たtrust boundaryを`engine/memory`に維持できる。
- Memory内部ではknown backing range、capacity、physical layout、local metadata relation等、allocator自身から検証可能なinvariantへ集中できる。

### Rejected Alternatives

- `engine/memory/low_level_allocators`自体をproject-wide trust rootとする。
  - 上位moduleがGeneral / Subsystem Allocatorではなくlow-level implementationを直接意識する構造になり、high-level allocator boundaryを弱める。
  - allocator implementation追加・変更時に上位側のtrust modelまで影響しやすい。

- allocator metadataのvalidityを別のGLCE allocatorで再帰的に証明する。
  - 最終的に別のmetadata authorityが必要となり、無限後退を解消できない。
  - bootstrappingとdependencyを不必要に複雑化する。

- すべてのAllocatorへ同一のper-allocation metadata modelを導入する。
  - Linear Allocator等、本来allocation identityを必要としないmechanismまで複雑化する。
  - allocatorごとのperformance goalとsemantic differenceを失う。

### Consequences

- 上位validatorは、Memory moduleが提供するallocation query結果をallocation-level validityのauthorityとして使用できる。
- 上位validatorはallocator metadataそのものを再帰的に検証しない。
- Free List based allocationとLinear based allocationではvalidation capabilityが異なることを明示的に受け入れる。
- `engine/memory`自身のvalidatorも、root assumptionから導出可能なcorruption detectionを行うのであり、arbitrary corruptionを完全に証明するものではない。
- guard page、sanitizer、MPU等の独立したdiagnostic / protection mechanismは、必要に応じてこのtrust boundaryを補強する別mechanismとして追加できる。

### Revisit Conditions

- Memory metadataをMemory domainとは独立したauthorityで常時検証するmechanismを正式に導入した場合。
- process isolation、MPU / MMU protection、shadow metadata等によりallocation validityのtrust model自体を再設計する場合。
- `engine/memory`より下位に、複数Allocator共通の明確なmemory protection / allocation authority layerを新設する場合。

### Related Documents

- `boundary_model.md`
- `memory_model.md`
- `validation_policy.md`
- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: Texture resource validation responsibilityをBMP Loader / Resource Core / Texture CPU Resourceへ分離する

**Status:** Partially Superseded（External Trust BoundaryとOwnershipの分離は維持。共通Texture Metadata型は廃止）  
**Update (2026-11-26):** BMP LoaderによるExternal Formatの検証・NormalizationとCPU ResourceによるStorage Ownershipの分離は維持する。ただし旧Resource Coreは2026-10-15に廃止され、今回さらに`texture_resource_info_t`を廃止した。CPU側は`texture_cpu_pixel_layout_t`、GPU側は`texture_gpu_config_t`で表現する。以下の旧型・配置・Validator名は当時の設計履歴である。2026-11-26「TextureのCPU側Pixel RepresentationとGPU側Storage Formatを分離する」を参照する。  
**Date:** 2026-10-02  
**Scope:** Texture / Resource / Validation / Trust Boundary

### Decision

Texture resource pathでは、external BMP representationのtrust確立、GLCE共通texture metadataのsemantic validity、CPU-side resourceのownership / lifetimeを異なるresponsibilityとして分離する。

```text
External BMP file
    ↓ untrusted representation
BMP Loader
    external resource trust boundary
    - BMP header / layout / file rangeを検証
    - pixel representationをnormalize
    ↓ trusted normalized pixels
    + texture_resource_info_t candidate
Resource Core
    - texture_resource_info_tのsemantic owner
    - texture_resource_info_is_valid()でmetadata validityを定義
    ↓ valid texture metadata
Texture CPU Resource
    - trusted pixel storageとvalid metadataを保持
    - pixel storageのownership / lifetimeを管理
```

BMP Loaderはexternal BMP fileをGLCE内部で利用可能なtrusted pixel representationへ昇格させるtrust boundaryとする。BMP固有のformat validation、row layout導出、padding removal、channel order変換、orientation normalization等はLoader responsibilityとする。

`texture_resource_info_t`のwidth、height、channel_count、pixel_data_sizeおよびfield間relationのsemantic ownershipはResource Coreへ置く。これらのvalidityは`texture_resource_info_is_valid()`が一元的に定義する。

Texture CPU Resourceは、upstream trust boundaryで受理済みのpixel dataとvalidな`texture_resource_info_t`を受け取り、そのstorageのownershipとlifetimeを管理する。Texture CPU Resourceはexternal resource trust boundaryとしてBMP semanticやpixel element内容を再認証しない。

BMP Loader内部の`pixel_layout_t`は、validated headerからchecked transformationによって導出されるprivate processing contextとする。独立したpublic lifecycleや任意mutationを持たないため、standalone canonical validatorを設けず、initializer成功後はvalid-by-constructionとして扱う。

### Context

Texture pathのvalidationを整理する中で、BMP Loader、Resource Core、Texture CPU Resourceの各moduleがどこまで同じconditionを検査すべきかが問題となった。

特に、width / height / channel count / pixel data size relationをLoaderとCPU Resourceの双方で個別に定義すると、同一semanticのauthorityが複数moduleへ分散する。また、external BMPをnormalizationした後もCPU Resource側でBMP formatやpixel内容を再検査すると、trust boundaryが不明確になり、validation responsibilityとownership responsibilityが混在する。

一方、BMP Loader内部の`pixel_layout_t`は外部から直接受け取るdomain objectではなく、validated headerから一方向に構築され、その後のprivate processingだけで使用される。この型へ独立validatorを追加すると、checked transformationで成立させた同一relationを後段で重複して再検査する構造になる。

### Rationale

- external resourceのtrust確立位置をBMP Loaderへ限定できる。
- BMP固有format semanticをResource CoreやTexture CPU Resourceへ漏らさずに済む。
- texture metadataのsemantic authorityを`texture_resource_info_is_valid()`へ一元化できる。
- Texture CPU Resourceをpixel storageのownership / lifetime管理へ集中させられる。
- upstreamでtrustedとなったpixel representationをdownstreamで機械的に再認証せずに済む。
- private derived contextはchecked transformationによるvalid-by-constructionを利用でき、validator architectureを不必要に増やさずに済む。
- 将来BMP以外のLoaderやprocedural texture sourceを追加しても、Resource Core以降のmetadata semanticを共有できる。

### Rejected Alternatives

- BMP LoaderとTexture CPU Resourceの双方でwidth / height / channel count / pixel data size relationを個別に検査する。
  - 同一semanticの定義が複数moduleへ分散し、変更時に不整合が発生しやすい。

- Texture CPU Resourceをexternal resource trust boundaryとして扱い、pixel elementやBMP由来semanticを再検証する。
  - Loaderで成立済みのtrustを下流で再認証することになり、ownership responsibilityとformat validation responsibilityが混在する。

- Resource CoreへBMP固有のbit count、compression、row padding、orientation等のconditionを持たせる。
  - GLCE共通texture metadataへsource-format固有semanticが流入する。

- `pixel_layout_t`へstandalone canonical validatorを設け、各private helperで再検証する。
  - private checked transformationで成立させたrelationを重複検証することになり、現在のlifecycleに対してvalidatorの責務が過大になる。

### Consequences

- `texture_resource_info_is_valid()`はtexture metadataのsemantic validityを検査し、pixel storageの存在、allocation validity、ownership relation、pixel element内容は検査しない。
- BMP Loaderはexternal BMPの受理可否とnormalization responsibilityを持つ。
- Texture CPU Resourceのcanonical validityは、validな`resource_info`とowned live pixel storage、およびそのownership relationを中心に構成する。
- Texture CPU Resource内では`resource_info`固有semanticを再定義せず、Resource Coreのvalidatorへ委譲する。
- BMP Loader内部の`pixel_layout_t`はinitializer成功後のinternal contractをprivate helper間で信頼する。
- GPU / device固有のtexture size limit等はResource Coreのmetadata semanticへ含めず、Renderer Backend等のdevice-capability ownerで扱う。

### Revisit Conditions

- Texture CPU Resourceがexternal / untrusted pixel representationを直接受け取るAPIへ変更された場合。
- `texture_resource_info_t`が現在より広いresource semanticやstorage ownershipを持つ型へ変更された場合。
- BMP以外を含む共通Image Decoder / Loader layerを導入し、trust boundaryを上位へ再配置する場合。
- `pixel_layout_t`がmodule外へ公開される、複数moduleで共有される、または独立mutation / lifecycleを持つdomain objectへ昇格した場合。
- pixel storage provenanceやactual allocation sizeをResource contractとして厳密に追跡するownership descriptor等を導入した場合。

### Related Documents

- `boundary_model.md`
- `validation_policy.md`
- `glce_coding_style.md`
- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: GLCEのBoundary ModelをExternal Trust / Engine API Trust / Internal Integrityの3分類で正式化する

**Status:** Accepted  
**Date:** 2026-10-03  
**Scope:** Architecture / Boundary / Trust / Authority / Ownership / Validation

### Decision

GLCEでは、project-wideなboundary architectureを次の3種類で整理する。

```text
External Trust Boundary
    external / owner-uncontrolled domain
        ↓
    GLCE trusted representation

Engine API Trust Boundary
    Application / Frontend
        ↓
    Engine public API
        ↓
    Engine-controlled domain

Internal Integrity Boundary
    established Engine internal state
        ↓
    owner-managed invariant / ownership relation
```

各Boundaryは、少なくとも次の観点から記述する。

```text
Purpose
Boundary Owner
Outside
Inside
Admission / Trust Promotion
Outside Failure
Owner Failure
```

必要に応じて、semantic authority、resource authority、ownership / lifetime、provenance restriction、remaining external state等も併記する。

この3分類はmoduleを排他的に分類するものではない。同一moduleが複数種のBoundaryを持ってよい。

代表例:

```text
Loader
    External Trust Boundary

Platform System
    External Trust Boundary
    Engine API Trust Boundary
    Internal Integrity Boundary

Renderer
    Engine API Trust Boundary
    複数のInternal Integrity Boundary

Memory module
    Engine内部private domain
    caller request / storageとのboundary
    allocator-managed established stateのInternal Integrity Boundary
```

Boundary Modelはvalidation execution policyそのものではない。

canonical validatorをいつ実行するか、shallow / canonicalのどのdepthを使うか、BUILD_MODEごとのautomatic validation、`DATA_CORRUPTED`確定後のfail-stop / cleanup規則、FATAL / DEGRADED等のsystem state transitionは、それぞれ`validation_policy.md`または将来のError Handling architectureの責務とする。

Boundary Modelの正本は`boundary_model.md`とする。

### Context

#### 1. 発端はLoaderにおけるExternal Trust Boundaryだった

今回のBoundary Model整理は、Loaderのvalidation responsibilityを考えるところから始まった。

BMP / STL等のLoaderでは、外部fileのbytesをそのままEngine内部dataとして信用することはできない。

```text
external file bytes
    ↓
parse / validate / normalize
    ↓
trusted internal representation
```

このときLoaderは、単なるfile parserではなく、外部representationをGLCE内部representationとして受理するtrust boundaryを形成している。

この考え方を使うと、malformed fileやunsupported representationは、Engine内部corruptionではなく「boundaryを通過できなかったoutside input」として自然に扱える。

BMP Loaderでは、header / layout / file range / pixel representation等を確認し、正常に受理できたdataだけをnormalized internal representationへ昇格させる。

STL Loaderでも、external representationのparse / numeric validation / topologyとして必要な条件等をLoader側で確認した上で、Engine内部Geometryへ渡す。

この段階では、主に次の1本のBoundaryを意識していた。

```text
External
    ↓ Trust Boundary
Internal
```

#### 2. OS / Platformも同じ構造を持つことに気づいた

Loaderの考え方を他のmoduleへ適用すると、Platform Systemにも同種のBoundaryが存在する。

```text
OS / window system / device
    ↓
Platform System
    ↓
GLCE platform state / event representation
```

ただしPlatformはLoaderとは異なりresident systemであり、persistent stateを持つ。

そのため、次の2つを区別する必要が生じた。

```text
Outside fault
    OS / device / window / external channel側の異常

Owner failure
    Platform-owned established stateのintegrity failure
```

例えば、特定external channelのfailureをPlatformが明確に局所化でき、GLCE内部stateへ影響していないなら、そのchannelをreject / close / disableしてcontainできる可能性がある。

一方、Platform自身が管理しているestablished stateのinvariantが壊れているなら、それはoutside failureではない。

ここからBoundaryには「何をinsideへ入れるか」だけでなく、「outside側の異常とBoundary Owner自身の破損を分ける」という役割があることが明確になった。

#### 3. Application → Engineにも別種のTrust Boundaryが存在する

次に、ApplicationからEngineへ渡されるconfig、descriptor、value、array等を考えた。

Applicationは同一process内に存在していても、Engineが継続的integrityを保証しているdomainではない。

```text
Application-controlled value
    ↓
Engine API
    ↓ validate / normalize / copy / construct
Engine-controlled state
```

このBoundaryはexternal asset fileやOSとは性質が異なる。

ApplicationはGLCEの一部ではあるが、Engineに対してcallerであり、自身のvalueを自由に変更できる。

そのため、Engine API entryに来たvalueを「Engine内部で生成された型だからtrusted」とみなすことはできない。

ここで、External Trust Boundaryとは別に**Engine API Trust Boundary**を明示する必要が生じた。

#### 4. Engine内部にはTrust Promotionとは異なるIntegrity Boundaryがある

さらに、Registry、Allocator、Choco String、Ring Queue、Geometry、Texture Resource等を確認すると、外部dataをinternal representationへ昇格させるBoundaryとは別に、module自身がpersistent stateとinvariantを管理しているBoundaryが存在する。

```text
module-owned established state
    ↓
module API / validator
    ↓
owner-managed invariant
```

ここでは中心となる問いが異なる。

External Trust Boundaryでは、

```text
何をinsideへ受理してよいか
```

が中心である。

Internal Integrity Boundaryでは、

```text
誰がどのstate / ownership relation / invariantを管理しているか
```

が中心となる。

このため、第三の分類として**Internal Integrity Boundary**を採用した。

#### 5. 旧試行版のTrust / Resource Authorityの2軸は捨てず、横断軸へ移した

Boundary Modelの初期試行では、主に次の2軸で整理していた。

```text
Trust Boundary
Resource / Authority Boundary
```

Trust Boundaryはuntrusted representationからtrusted representationへの昇格を表し、Resource / Authority Boundaryはallocation identity、file handle、GPU object等について誰がauthorityを持つかを表す。

この区別自体は有効だった。

しかし、これだけではApplication → EngineとEngine内部state integrityの差を十分に表現できなかった。

そこで最終的には、

```text
External Trust Boundary
Engine API Trust Boundary
Internal Integrity Boundary
```

を主要categoryとし、

```text
trust
semantic authority
resource authority
ownership
lifetime
provenance
failure containment
```

を各Boundaryを分析する横断軸として残した。

つまり旧試行版を破棄したのではなく、**2軸の観察結果を3つの主要Boundary categoryへ再編した**。

### Boundary OwnerとFailureの整理

Boundaryを議論する中で、Boundary Ownerは「全部の異常をcorruptionとして判断するmodule」ではなく、主に次を決めるmoduleとして整理された。

```text
outside representationを受理するか
どのrepresentationへ変換するか
どこでownershipをcommitするか
outside failureをboundary外へcontainできるか
```

Boundary Owner自身のpersistent stateが壊れている場合は、outside input rejectionとは別問題である。

この区別により、例えば次を同じerror categoryへ押し込まずに済む。

```text
malformed BMP
    → Loaderがreject

OS / file stream error
    → Platform / Filesystemがexternal failureとして処理

invalid Application config
    → Engine APIがreject

allocator metadata corruption
    → Memory internal integrity failure
```

### Rationale

- External input rejectionとEngine internal integrity failureを同じ概念として扱わずに済む。
- Applicationを同一process内だからという理由だけでEngine trusted domainへ含めず、Engine API entryでtrust promotionを明示できる。
- Registry、Allocator、Container、Resource等のpersistent internal stateについて、誰がinvariant authorityを持つかを明確にできる。
- Loader / Platform / Filesystem / Memory / Renderer等、性質の異なるmoduleを共通語彙で議論できる。
- `DATA_CORRUPTED`等のresult classificationと、Boundary architectureそのものを分離できる。
- canonical validationのdepth / timingをBoundary categoryから機械的に導出せず、既存のoperation semantics / semantic-owner modelを維持できる。
- trust、authority、ownership、lifetime、provenanceを一つの概念へ潰さず、必要に応じて重ねて分析できる。
- outside failureをcontainできる場所と、inside integrityを失った場所を区別でき、将来のfault isolation / process isolation設計へ接続しやすい。
- AIによる将来のreviewで「このmoduleはなぜここを検査するのか」「このfailureは誰の責任か」という問いを復元しやすくなる。

### Rejected Alternatives

#### Trust BoundaryとResource / Authority Boundaryの2軸だけを正式モデルとする

初期試行では、この2軸だけで十分か検討した。

```text
Trust Boundary
Resource / Authority Boundary
```

しかし、Application → Engineのcaller-controlled inputと、Engine内部のestablished state integrityの差を表すには粒度が粗かった。

また、Trust Boundaryだけでは「外から何を入れるか」と「内部で誰がstateを守るか」が同じ語彙へ寄りすぎる。

そのため、2軸は横断的観点として残し、主要categoryを3分類へ発展させた。

#### Boundaryごとに専用のvalidation depthを固定する

Boundary categoryごとに、例えば、

```text
External Trust Boundary → canonical
Engine API Boundary     → shallow
Internal Integrity      → canonical
```

のような固定規則を設ける案は採用しなかった。

validation depthは、実際にoperationがconsumeするstate、memory safety requirement、finite execution requirement、ownership closure、performance cost等からmodule / API単位で決めるべきだからである。

Boundary ModelがValidation Policyを上書きすると、既に確立しているsemantic-owner modelやAPI-specific validation depthの考え方が弱くなる。

#### Boundary Ownerだけがcanonical validationを実行する

一時、state / Boundary Ownerだけがcanonical validatorを実行し、forwarding / downstream moduleではcanonical validationを行わないという強いルールを検討した。

この案は「責任者を1箇所へ固定できる」という点では魅力があった。

しかし、実際のAPIでは、

- read-only operationでもownership closureをconsumeする場合がある。
- mutation operationではpostcondition diagnosticが有効な場合がある。
- getterでもoutput viewを安全に公開するために必要なdepthが異なる。
- private helperでも自身が直接consumeするsemantic preconditionは必要になり得る。

など、operation semanticsごとの差が大きい。

Ownerだけというルールは、validation responsibilityとvalidation executionを混同し、かえって例外を増やすと判断した。

そのため、Boundary Ownerはtrust / authorityの概念として残し、canonical validationをいつ実行するかは`validation_policy.md`へ委ねる。

#### Boundary Ownerにprovenance-awareなresult reclassificationを持たせる

下位moduleが`INVALID_ARGUMENT`を返した場合に、上位Boundary Ownerがinput provenanceを調べ、Engine内部producer由来なら`DATA_CORRUPTED`へ再分類する案も検討した。

```text
lower API
    ↓ INVALID_ARGUMENT
Boundary Owner
    ↓ provenance check
internal producer由来なら DATA_CORRUPTED
```

この案はroot causeをより正確に表現できる可能性がある。

しかし採用しなかった。

理由:

- value provenanceを保持・追跡する追加mechanismが必要になる。
- caller contextによって同じ下位failureの意味が変わる。
- `result_convert()`が単純なlayer間mappingではなくなる。
- moduleが上位call graphやproducer identityを意識するようになる。
- valueが複数moduleを経由した場合のprovenance ownershipが複雑になる。
- exact root causeが分からない状況でも「内部由来らしい」という推測でpanic-class resultへ昇格する危険がある。

この問題は、後述するresult classification decisionで、consumerは観測可能なfailureだけを分類するという方針へ整理した。

#### Resultとは別にFault Context / Fault Managerを導入する

議論中には、result codeだけではroot causeとsystem stateを表現しきれないとして、次のような別軸を導入する案も検討した。

```text
Result
    operation result

Fault
    integrity / trust / provenance context

Subsystem State
    RUNNING / DEGRADED / FATAL
```

また、`engine/fault`等の専用domainを設け、dynamic allocationを使わないfault recordを保持する案も考えた。

これは将来的なError Handling architectureとしては成立し得る。

しかし今回のBoundary Modelを成立させるために必要なmechanismではなかった。

Boundary整理と同時にFault infrastructureまで導入すると、

- system state transition
- logging
- fault lifetime
- fault propagation
- recovery / shutdown

まで同時に設計する必要が生じ、現在の問題を超えてscopeが拡大する。

したがって今回は採用せず、Error Handling architectureの将来課題として残す。

### Consequences

- `boundary_model.md`をproject-wideなBoundary architectureの正本とする。
- `validation_policy.md`はvalidation execution、depth、result classification、fail-stopの正本として維持する。
- module固有のBoundaryはheaderのModule Boundary Contractおよび必要なsource documentationで具体化する。
- Boundary Ownerであることだけを理由にcanonical validationを毎回実行しない。
- Boundary categoryからFATAL / DEGRADED等のsystem stateを機械的に決定しない。
- External Trust Boundaryでは、outside inputのinvalidityをinside corruptionと区別する。
- Engine API Trust Boundaryでは、Application / Frontend-controlled inputをEngine-owned stateへtrust promotionする位置を明示する。
- Internal Integrity Boundaryでは、module-managed established state / ownership relation / invariantのauthorityを明確にする。
- trust / authority / ownership / provenanceは3種Boundaryとは別の横断軸として使用する。
- `engine/memory`をallocation-level validation trust rootとする既存Decisionは、本Boundary ModelのMemory-specificな具体化として維持する。
- BMP / STL Loader等のexternal resource validationは、External Trust Boundaryの具体例として扱う。

### Revisit Conditions

- Application / Engine boundaryそのものを廃止または大幅再設計した場合。
- Engine Frontendを複数導入し、Engine API Boundaryが現在と異なるtrust topologyを持つ場合。
- process isolationにより現在のin-process module boundaryがIPC / protocol boundaryへ移行した場合。
- capability / permission model等、authorityを型やhandleで明示的に表すarchitectureを導入した場合。
- Fault Manager / Supervisor等を正式導入し、Boundary ownershipとfault containmentを別のformal modelで表現する必要が生じた場合。
- module間でshared mutable stateを大規模に導入し、現在のowner-centric integrity modelでは表現できなくなった場合。

### Related Documents

- `boundary_model.md`
- `validation_policy.md`
- `design_notes.md`
- `project_policy.md`
- `glce_near_term_todo.md`

---

## Decision: caller-controlled input failureとestablished internal state corruptionを区別し、`DATA_CORRUPTED`をvalidator failureから機械的に導出しない

**Status:** Accepted  
**Date:** 2026-10-03  
**Scope:** Validation / Error Classification / Engine API Boundary / Internal Integrity

### Decision

GLCEでは、invalidな値またはstateを検出したとき、`is_valid() == false`という事実だけから`DATA_CORRUPTED`を機械的に返さない。

result classificationの主要な判断軸を、次のように定める。

```text
caller-controlled input
    ↓ validity failure
原則 INVALID_ARGUMENT
または operation semanticsに応じたrecoverable result

established internal state
    ↓ canonical integrity failure
DATA_CORRUPTED candidate
```

External Trust Boundaryでは、trust promotion前のcandidate / external representationのinvalidityは、原則としてboundary固有のrecoverable rejectionとして扱う。

```text
malformed / unsupported external representation
    ↓
UNSUPPORTED_FILE / RUNTIME_ERROR / I/O result 等
```

`DATA_CORRUPTED`は、正規のlifecycleを経て成立済みであり、module / Engineがvalidであることを前提として管理しているstateについて、internal invariant / ownership relation / metadata等のintegrity failureを確認した場合に使用する。

型がopaqueかpublic structかは、本質的なclassification axisとはしない。

重要なのは、API call時点で誰がそのstateをcontrolしているか、そしてそのstateがすでにtrusted / established internal stateとして成立しているかである。

```text
public representation
    ≠ 必ず caller-controlled input

opaque representation
    ≠ それだけで DATA_CORRUPTED
```

例えば`engine/memory`以下はEngine内部private domainであるため、`free_list_allocator_t`や`linear_allocator_t`のstruct definitionが内部headerから見えることは、Application-controlled public valueであることを意味しない。

initialize成功後のallocator stateはestablished internal stateとして扱える。

一方、rollback point、allocation size、memory tag、ID、config等、operationへ持ち込まれるvalueは、それぞれのAPI contractに従ってcaller-controlled inputとして分類できる。

### Context

#### 1. 出発点は「validator failureを`DATA_CORRUPTED`と呼んでよいのか」という疑問だった

Validation Policy横断適用を進める中で、canonical validatorの整備が進み、多くのAPIで次のようなpatternが現れた。

```text
if (!xxx_is_valid(value_or_object)) {
    return DATA_CORRUPTED;
}
```

成立済みinternal objectについては自然に見える。

しかし、callerから渡されたvalueまで同じ分類にすると問題がある。

例えばApplicationがconfig fieldを書き換え、Engine APIへinvalid configを渡した場合、Engine自身のinternal stateはまだ何も壊れていない。

```text
Application
    invalid config
        ↓
Engine API
```

ここでcanonical validatorがfalseだったという理由だけで`DATA_CORRUPTED`を返すと、

```text
caller input error
    ↓
internal corruption signal
```

という意味の反転が起こる。

`DATA_CORRUPTED`をfail-stop / panic-class signalとして扱う設計では、この誤分類は特に重い。

#### 2. 最初は「opaque object / public value」で分類できると考えた

この問題への最初の整理として、次のheuristicを検討した。

```text
opaque object
    → moduleだけが内部を変更できる
    → invalidなら DATA_CORRUPTED と考えやすい

public value
    → callerが自由に変更できる
    → invalidなら INVALID_ARGUMENT と考えやすい
```

この考え方は多くの既存moduleによく当てはまった。

例えば、

- `choco_string_t`はopaque objectで、内部buffer / len / capacityをChoco String moduleが管理する。
- `texture_resource_info_t`はcallerからvalueとして渡される。
- `aabb_3d_t`もcaller-provided valueとして使用される。

そのため一時点では、

```text
opaque → DATA_CORRUPTED
public value → INVALID_ARGUMENT
```

を一般則にできる可能性があると考えた。

#### 3. Memory moduleを検討して、representation visibilityは本質ではないと分かった

その後、`free_list_allocator_t`と`linear_allocator_t`を確認すると、両者はstruct definitionがheader上に存在する。

ただしこれは、Applicationが直接mutable valueとして扱うためではない。

`engine/memory`以下はEngine internal private moduleであり、allocator objectをcaller-side storageへ置く必要がある等のimplementation reasonによってrepresentationが内部headerへ見えているだけである。

initialize成功後のallocator stateは、正規APIを通して成立したmodule-managed stateである。

つまり、

```text
struct definitionが見える
```

ことと、

```text
caller-controlled inputである
```

ことは同義ではない。

ここで分類軸をrepresentationからauthority / lifecycleへ移した。

最終的な軸は、

```text
caller-controlled input
established internal state
```

となった。

#### 4. `INVALID_ARGUMENT`へ寄せると、本当のinternal corruptionを逃すのではないかを検討した

次に問題となったのは逆方向である。

Engine内部module Aのbugによってinvalid valueが生成され、それをmodule Bへ渡した場合を考えた。

```text
Module A
    bug
    ↓ invalid value
Module B
    ↓ validation failure
INVALID_ARGUMENT
```

root causeはEngine内部bugである。

それにもかかわらずBが`INVALID_ARGUMENT`を返すと、本当は`DATA_CORRUPTED`にすべきfailureを逃しているように見える。

ここから、value provenanceを追跡し、Engine内部producer由来ならconsumer側または上位layerで`DATA_CORRUPTED`へ再分類する案を検討した。

しかし最終的に採用しなかった。

module Bから観測できる事実は、

```text
APIへ渡されたinputがrequired validityを満たしていない
```

ということだけである。

Bは、そのvalueが、

- Applicationにより壊されたのか
- module Aのimplementation bugで生成されたのか
- memory corruptionによって変化したのか
- stale / incorrect data flowによって渡されたのか

を一般には判定できない。

その原因を推測してpanic-class resultへ昇格するより、Bは自身のAPI contractとして観測できるfailureを返す方がmodule responsibilityが明確である。

```text
consumerは原因を推測しない
consumerは観測可能なinput failureを分類する
```

さらに、Bがinvalid inputをrejectすれば、B自身のtrusted stateへそのvalueを取り込まずに済む。

つまり、

```text
Bのinternal stateはまだ壊れていない
```

可能性が高い。

一方、Aがinvalid valueを自身のpersistent / established stateへcommitしているなら、A自身のcanonical validation、Commit eligibility、Postcondition validation、Validation Report等がcorruption detection pointになり得る。

```text
Module A
    established stateを構築 / mutate
        ↓
    canonical / postcondition diagnostic
        ↓
    DATA_CORRUPTED
```

Aが単なるtemporary valueを誤生成しただけでestablished stateを壊していない場合は、operation failureとして局所化されてもよい。

この検討により、**internal bugを必ずその最初のconsumerで`DATA_CORRUPTED`へ分類することは要求しない**と決めた。

#### 5. 逆方向の誤分類の方が危険であることを重視した

さらに重要だったのは、`INVALID_ARGUMENT`にすべきfailureを`DATA_CORRUPTED`へ誤分類する方向である。

例えばApplicationのbugでinvalid configが渡された場合、Engine内部stateが健全でも、

```text
Application bug
    ↓ invalid input
Engine
    ↓ DATA_CORRUPTED
fail-stop / panic-class handling
```

へ進む可能性がある。

将来`DATA_CORRUPTED`をFATAL system stateへ結びつける場合、この誤分類によって、本来rejectして継続可能だったApplication input errorだけでsystem全体を停止する可能性がある。

そのため、今回のDecisionでは次の非対称性を明示的に受け入れる。

```text
false negative側
    internal producer bugがconsumerではINVALID_ARGUMENTとして見える可能性
    → 許容する

false positive側
    caller input errorをDATA_CORRUPTEDへ昇格する
    → 強く避ける
```

これは「corruption detectionを弱くする」ことを目的としたものではない。

`DATA_CORRUPTED`へ強いfail-stop semanticsを持たせる以上、そのsignalにはestablished internal stateが壊れているという追加根拠を要求する、という設計判断である。

### Existing Code Audit

今回のルールが既存GLCEへ適用可能かを確認するため、Validation Policy横断適用済みmoduleを中心にsource auditを行った。

結果として、既存codeの多くはすでにこの考え方と整合していた。

#### `texture_resource_info_t` / Texture CPU Resource

2026-11-26注記: 以下は当時のSource Auditの記録である。旧`texture_resource_info_t`は廃止済みであり、現行Texture表現は2026-11-26のTexture表現分離Decisionを参照する。ここで説明するcaller-controlled inputと内部stateの区別は維持する。

`texture_cpu_resource_create()`では、callerから渡された`texture_resource_info_t`がinvalidなら`RESOURCE_INVALID_ARGUMENT`とする。

```text
texture_resource_info_t
    caller-controlled input
        ↓ invalid
RESOURCE_INVALID_ARGUMENT
```

一方、valid inputをcopyして構築した`texture_cpu_resource_t`について、Commit eligibilityのcanonical validationが失敗した場合は`RESOURCE_DATA_CORRUPTED`とする。

```text
valid resource_info
    ↓ copy / construct
texture_cpu_resource_t candidate
    ↓ module-created internal state
canonical failure
    ↓
RESOURCE_DATA_CORRUPTED
```

また、成立済みTexture CPU Resource内部に保持される`resource_info`が後のcanonical / shallow validationでinvalidなら、それはresource-owned established stateのintegrity failureとして扱える。

この構造は今回のDecisionの代表例となった。

#### `choco_string_t`

`choco_string_t`はopaque objectであり、object自身とowned bufferのlifetime / representationをChoco String moduleが管理する。

`choco_string_copy()`の`src_` / `dst_`は、Module Boundary Contract上、Choco String APIが生成しlifetime中にあるestablished objectである。

したがって、DEBUG / TESTのcanonical validationで`src_`または`dst_`がinvalidと判定された場合は`CHOCO_STRING_DATA_CORRUPTED`でよい。

一方、`src_ == NULL` / `dst_ == NULL`はAPI input contract violationとして`INVALID_ARGUMENT`となる。

```text
NULL input
    → INVALID_ARGUMENT

established choco_string state invalid
    → DATA_CORRUPTED
```

さらにcopy後の`dst_` postcondition failureは、validと仮定していたmodule-managed stateをChoco String自身がmutationした後のfailureであり、`DATA_CORRUPTED`の根拠がより強い。

#### `ring_queue_t`

Ring Queueでは、queue自身はopaque established stateであるため、canonical failureを`RING_QUEUE_DATA_CORRUPTED`としている。

一方、`ring_queue_push()` / `pop()`へcallerが渡した`element_size_` / `element_align_`がqueue formatと一致しない場合は、caller-controlled conditionとして`RING_QUEUE_INVALID_ARGUMENT`となる。

```text
queue state invalid
    → DATA_CORRUPTED

caller-provided element format mismatch
    → INVALID_ARGUMENT
```

この区別も今回のDecisionと直接一致する。

#### `aabb_3d_t`

`aabb_3d_t`はvalueとしてAPIへ渡される。

`aabb_3d_vertices_get()`でinvalid AABBを受け取った場合は`AABB_3D_INVALID_ARGUMENT`となる。

これはcaller-controlled valueのinvalidityをinternal corruptionへ昇格しない例である。

#### Memory Allocators

`free_list_allocator_t` / `linear_allocator_t`はrepresentationがEngine内部headerから見えるが、`engine/memory`以下はEngine private domainである。

正規initialize後のallocator stateはestablished internal stateとして扱う。

したがってallocator自身のcanonical invariant破損は`DATA_CORRUPTED` candidateである。

一方、allocation size、pointer、tag、rollback point等のoperation inputはcaller-controlled requestであり、それぞれ`INVALID_ARGUMENT` / `BAD_OPERATION`等のAPI semanticsに従う。

この確認により、representation visibilityをclassification axisとする必要がないことが再確認された。

#### Filesystem / FS Stream

Filesystem系では、

```text
fullpath / mode / read size
    → caller input

filesystem_t / fs_stream_t wrapper state
    → established internal state

FILE*内部のposition / EOF / error
    → external authority state
```

が既に分離されていた。

caller input failure、wrapper corruption、external I/O failureを同じresult categoryへ潰さない現在の構造は、Boundary Modelおよび今回のclassificationと整合する。

#### Geometry

Geometry object自身はopaque established stateとして扱える。

source vertex / AABB等のcaller-controlled valueについては、upstream trust boundaryまたはsemantic-consuming operationでvalidityを確認する。

今回source auditで見つかったdirect vertex import経路のvalidation gapは、現在進行中のValidation Policy横断適用でEngine API Trust Boundary側へvalidationを配置することで解消する方針とした。

Geometry constructor側は、upstreamで成立済みのsource semanticを信頼し、単純copyだけを理由にelement semantic validationを重複しない現在のsemantic-owner modelを維持する。

### Rationale

- `DATA_CORRUPTED`を「validatorがfalseだった」という実装詳細ではなく、stateのtrust / lifecycle文脈に基づいて分類できる。
- Application / Frontend-controlled inputをEngine corruptionと誤認しにくくなる。
- fail-stop / panic-class resultのfalse positiveを減らせる。
- consumer moduleがproducer provenanceやcall graphを知る必要がない。
- result conversionを単純なlayer間mappingとして維持しやすい。
- Engine内部bugをproducer側のCommit eligibility / Postcondition / canonical diagnosticで局所化できる。
- opaque / public structというC implementation detailにarchitecture ruleを依存させずに済む。
- `engine/memory`のようなinternal visible structを自然にestablished internal stateとして扱える。
- existing Validation Policyのsemantic owner、trusted internal contract、stable boundary、Commit eligibilityと自然に接続できる。
- BMP / STL等のExternal Trust Boundaryでは、malformed external dataをEngine corruptionへ誤分類せずに済む。
- `DATA_CORRUPTED`に強いfail-stop semanticsを与えたまま、その適用対象だけを慎重にできる。

### Rejected Alternatives

#### `is_valid() == false`を一律`DATA_CORRUPTED`とする

最も単純な実装規則ではある。

しかしvalidatorは、caller-controlled value、trust promotion前candidate、established internal stateのいずれにも使用できる。

同じvalidator failureでも意味は同じではない。

```text
invalid caller config
invalid external candidate
invalid established object
```

をすべて`DATA_CORRUPTED`へ分類すると、recoverable input failureとinternal integrity failureが混在する。

特にfail-stop / panic-class handlingと組み合わせた場合、Application bugだけでEngine全体を停止する可能性があるため採用しなかった。

#### `opaque object → DATA_CORRUPTED / public struct → INVALID_ARGUMENT`を正式規則とする

議論途中では有力なheuristicだった。

しかし、`free_list_allocator_t` / `linear_allocator_t`のようにEngine内部private typeでありながらstorage理由でstruct definitionが見える型がある。

またopaque typeでも、正規objectではないarbitrary pointerをcallerが渡した場合、opacityだけから「内部stateが壊れた」と断定できるわけではない。

したがってrepresentation visibilityではなく、caller controlとestablished lifecycleを主要軸とした。

#### Engine内部producer由来の`INVALID_ARGUMENT`をconsumer側で`DATA_CORRUPTED`へ変換する

root causeを表現する点では魅力がある。

しかしconsumerには一般にproducer originを判定する責務も情報もない。

この規則を導入すると、API resultが引数の値だけでなくcall provenanceへ依存する。

```text
same invalid value
    Application由来 → INVALID_ARGUMENT
    internal module由来 → DATA_CORRUPTED
```

を実現するにはprovenance trackingが必要であり、module間couplingが増える。

そのため採用しなかった。

#### 上位layerの`result_convert()`でinternal provenanceを見て再分類する

下位moduleを単純に保ちつつ、上位layerだけでroot causeを補正する案も検討した。

しかし、上位layerが全producer / consumer relationを知る必要があり、result conversionがarchitecture-specific reasoningを持つことになる。

また、複数layerを経由した場合に「どの時点のprovenanceを正本とするか」が不明確になる。

通常の`result_convert()`を単純なcategory mappingとして維持する方が理解しやすいため採用しなかった。

#### Boundary Ownerだけが最終corruption classificationを行う

Boundary Ownerへclassification authorityを集中させる案も検討した。

しかし、Boundary Ownerの概念はtrust admission / authority / containmentを説明するためのものであり、すべてのoperation failureのroot cause classifierとすると責務が広すぎる。

各module APIが自身の観測可能なconditionを分類し、established state integrityを所有するmoduleが自身のcanonical failureを`DATA_CORRUPTED`として扱える現在の方が局所的である。

#### Resultとは別にFault Contextを必須化する

```text
result = INVALID_ARGUMENT
fault.origin = INTERNAL
fault.severity = CORRUPTION
```

のように、operation resultとroot-cause metadataを分離する案も理論上は可能である。

これによりconsumer resultを単純に保ちながらinternal bug情報を保持できる。

しかし現時点では、fault contextのlifetime、propagation、storage、logging、system state transition等を追加設計する必要があり、問題規模に対して過剰である。

将来Error Handling architectureが成熟し、実際にroot-cause propagationが必要になった場合の再検討候補とする。

#### `DATA_CORRUPTED`を弱いrecoverable resultへ変更する

誤分類時の影響を減らすため、`DATA_CORRUPTED`自体を通常errorへ弱める案は採用しない。

Established internal stateのintegrity failureを検出した場合に、suspect ownership graphを辿ったcleanupや通常operationを継続しないという現在のfail-stop思想には価値がある。

問題は`DATA_CORRUPTED`が強すぎることではなく、**その強いsignalをcaller-controlled inputへ安易に適用すること**である。

そのためsignal semanticsは維持し、classification criteriaを厳密にした。

### Consequences

- caller-controlled inputのchecked validity failureは原則`INVALID_ARGUMENT`、`BAD_OPERATION`その他のrecoverable resultへ分類する。
- External Trust Boundaryのinvalid candidateは`UNSUPPORTED_FILE`、runtime / I/O result等のboundary固有rejectionへ分類する。
- established internal stateのcanonical integrity failureは`DATA_CORRUPTED` candidateとする。
- `is_valid() == false`だけを理由に`DATA_CORRUPTED`を返さない。
- struct definitionのvisibilityをclassification ruleに使用しない。
- consumerはinput provenanceを推測してresultを再分類しない。
- internal producer bugがconsumer側では`INVALID_ARGUMENT`として表面化する可能性を許容する。
- producerがestablished stateを壊した場合は、producer側canonical validation / Commit eligibility / Postcondition / Validation Report等をcorruption detection pointとして利用する。
- temporary value生成bugがestablished stateを壊さずconsumerにrejectされた場合、recoverable operation failureとして局所化されることを許容する。
- `DATA_CORRUPTED`確定後のfail-stop policyは維持する。
- `DATA_CORRUPTED`が将来FATAL stateへ接続される場合でも、caller input errorから誤ってFATALへ遷移しにくいclassification foundationを得る。
- result propagation / `result_convert()`はprovenance-aware logicを持たず、現在の単純な変換を維持できる。
- Validation Policy横断適用では、このruleをproject-wideな`INVALID_ARGUMENT` / `DATA_CORRUPTED`分類基準として使用する。

### Revisit Conditions

- Resultとは別に正式なFault Context / Error Contextを導入し、root cause provenanceをlosslessに伝播する必要が生じた場合。
- Engine APIへcapability handleやvalidated descriptor等を導入し、caller-controlled / trusted stateの区別が型system上明示されるようになった場合。
- process isolationによりmodule間failure provenanceをprotocol metadataとして保持する必要が生じた場合。
- `DATA_CORRUPTED`のsystem-level semanticsをpanic / fail-stopから大きく変更した場合。
- Application / Engineのtrust relationを再設計し、Application stateの一部をEngineが直接authority管理する構造へ変更した場合。
- production diagnosticsでinternal producer bugのroot cause追跡が実際に不足し、provenance-aware telemetryの導入価値が複雑性を上回ることが確認された場合。

### Related Documents

- `validation_policy.md`
- `boundary_model.md`
- `design_notes.md`
- `project_policy.md`
- `glce_near_term_todo.md`



---

## Decision: `Commit eligibility`を独立phaseとして廃止し、result candidate validationを`Result validation`として分離する

**Status:** Accepted
**Date:** 2026-10-05
**Scope:** Coding Style / Validation / Function Phase Model

### Decision

GLCEのfunction internal phase modelでは、`Commit eligibility`を独立phaseとして使用しない。

関数内部の処理phaseは、必要に応じて以下の語彙を使用する。存在しないphaseを機械的に追加しない。

```text
Preconditions
Prepare
Preflight
Result validation
Commit
Postconditions
Output
Cleanup / rollback
```

各phaseの責務を以下のように整理する。

```text
Preconditions
    operation開始前にcaller / API contractとして成立している必要があるconditionを確認する。

Prepare
    後続処理に必要なtemporary、candidate、derived value、resource等を準備する。
    operationのsemantic effectはまだ成立させない。

Preflight
    operationのsemantic effectを開始する前に、
    resource、capacity、target、relation等からoperationを実行可能か確認する。

Result validation
    Prepare等で構築したresult candidateが、
    APIがsuccess時に保証するoutput contractを満たしているか確認する。

Commit
    existing semantic state、ownership、lifecycle、registration、
    external state等に対するsemantic transitionを成立させる。

Postconditions
    Commit完了後のstable stateがcontractを満たしているか確認する。

Output
    確定済みのresult、value、borrowed view、status、ID等をcallerへ伝達する。
    Output自体はmodule-owned semantic stateのtransitionを意味しない。

Cleanup / rollback
    必要なoperationに限り、failure時のresource解放またはstate restorationを行う。
```

`Commit eligibility`で扱っていた検査は、その目的に応じて以下へ分離する。

```text
operationを実行可能か確認する
    → Preflight

constructed resultがoutput contractを満たすか確認する
    → Result validation

Commit後のstable stateがcontractを満たすか確認する
    → Postconditions
```

### Context

`glce_config_utility_key_value_parse()`のvalidation documentationを整理する中で、result candidateをcallerへOutputする前のvalidationをどのphaseへ分類するかを再検討した。

このAPIでは概念的に次の処理を行う。

```text
Prepare
    temporaryなkey/value viewを構築する
        ↓
validation
    temporary viewがsuccess時のAPI contractを満たしているか確認する
        ↓
Output
    validated viewをcallerのoutput variableへcopyする
```

このvalidationを`Commit eligibility`と呼ぶ案では、API自身がmodule-owned semantic state、ownership、lifecycle等をCommitしていないにもかかわらず、存在しないCommitに対するeligibilityという不自然さが生じた。

一方、このvalidationを`Postconditions`と呼ぶ案では、caller-visibleなOutputを行う前のtemporary candidateを検査しているため、Commit後のstable state validationと同じphase名へまとめると意味が曖昧になる。

この問題を整理した結果、result candidateを構築した後、そのcandidateがsuccess時のoutput contractを満たしているかを確認する処理を`Result validation`として独立して表現する方が、実際のoperation semanticsと一致すると判断した。

この整理により、pureなresult construction operationは例えば次のように表現できる。

```text
Preconditions
    ↓
Prepare
    ↓
Result validation
    ↓
Output
```

一方、既存stateを変更するstateful operationは例えば次のように表現できる。

```text
Preconditions
    ↓
Prepare
    ↓
Preflight
    ↓
Commit
    ↓
Postconditions
    ↓
Output
```

ここで`Result validation`と`Postconditions`は目的が異なる。

```text
Result validation
    callerへ返すresult candidateのvalidityを確認する

Postconditions
    Commitによって成立したstable stateのvalidityを確認する
```

また、`Preflight`はresult validityではなく、semantic effectを開始する前のoperation feasibilityを確認するphaseとして維持する。

### Rationale

- result candidate validationを、存在しないCommitへ結びつけずに表現できる。
- `Preflight`、`Result validation`、`Postconditions`の問いをそれぞれ分離できる。
- pure output operationとstateful operationを同じphase vocabularyで自然に表現できる。
- `Commit`を既存semantic state、ownership、lifecycle等のtransitionへ限定できる。
- `Output`を、確定済みresultをcallerへ伝達する処理として明確に維持できる。
- API success contractを満たすtemporary resultをOutput前に検査する一般的な実装patternを、直接的な名称で表現できる。
- phase名を増やすこと自体を目的とせず、実際に異なる責務だけを区別できる。

### Rejected Alternatives

#### `Commit eligibility`を維持し、result publicationもCommitとして扱う

caller-visibleなoutputへresultをcopyすることまでCommitの意味を広げる案を検討した。

しかし、getterやvalue conversion等のpure OutputまでCommitと解釈すると、`Commit`と`Output`の区別が弱くなる。

GLCEでは、existing semantic state、ownership、lifecycle等のtransitionを`Commit`とし、成立済みresultのcallerへの伝達を`Output`として分離する方がoperation semanticsを直接表現できると判断した。

#### result candidate validationを`Postconditions`とする

APIがsuccess時に保証するconditionを検査しているという意味では、postcondition validationと呼ぶことも可能である。

しかし、temporary candidateをOutput前に検査する処理と、Commit後のstable stateを検査する処理ではvalidation対象とtimingが異なる。

両者を同じphase名へまとめるより、前者を`Result validation`、後者を`Postconditions`として分離する方が明確であると判断した。

#### genericな`Check` phaseを導入する

`Check`はinput validation、resource availability、candidate validity、stable state validation等のいずれにも使えるため、phase名だけでは何を確認しているか分からない。

各validationの目的をphase名から読み取れるようにするため採用しなかった。

#### `Output eligibility`を導入する

callerへOutputしてよいかを確認するphaseとして`Output eligibility`を設ける案も検討した。

しかし、実際に検査している対象はOutput operationそのものではなく、Outputしようとしているresult candidateのvalidityである。

このため、対象を直接表現する`Result validation`を採用した。

### Consequences

- function internal phase modelから`Commit eligibility`を削除する。
- operation feasibilityの確認は`Preflight`で扱う。
- result candidateのsuccess contract validationは`Result validation`で扱う。
- Commit後のstable state validationは`Postconditions`で扱う。
- pure result construction / conversion等では、必要に応じて`Preconditions → Prepare → Result validation → Output`を使用する。
- stateful mutation / ownership transition等では、必要に応じて`Preconditions → Prepare → Preflight → Commit → Postconditions → Output`を使用する。
- すべてのfunctionへすべてのphaseを機械的に追加しない。
- `validation_policy.md`および`glce_coding_style.md`のfunction phase / validation記述は、本Decisionに合わせて更新する。

### Revisit Conditions

- `Result validation`と`Postconditions`の区別が実装上ほとんど機能せず、phase vocabularyを単純化した方が理解しやすいことが確認された場合。
- caller-visible output自体にownership / lifecycle transition等のsemantic Commitを伴うAPI patternが増え、`Output`と`Commit`の関係を再定義する必要が生じた場合。
- transaction modelやerror handling architectureを導入し、function phase全体を別のformal modelで整理する場合。

### Related Documents

- `validation_policy.md`
- `glce_coding_style.md`

## Decision: Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する

> **Follow-up (2026-12-22):** 2026-12-22の5 ID構成確定Decisionを参照。旧Textured Material専用Registry案は今回採用しない。

**Status:** Partially Superseded（Phong Materialの名称・意味とRegistry共有の判断は2026-11-24 Decisionで更新。以下の本文は2026-10-09時点の設計履歴）  
**Update (2026-11-24):** `untextured_material_t`と対応するLoader / Registry / Pipelineは`phong_material_t`と`phong_material_*`へ改名済み。Phong反射特性はUntextured Mesh専用ではない。異なるMesh間のMaterial / Texture Registry共有を却下する判断は、具体的な共有用途が判明したため確定方針ではなくなった。ただしRegistryインスタンスの共有化やRenderer FrontendのOwnership再編は未実施であり、Textured Mesh・Text Rendering等の実装後に再評価する。`texture_map_t` / `textured_material_t`の最終的な利用形態も未確定。後続の2026-11-24 Decisionsを参照する。  
**Update (2026-11-02):** 本DecisionはRenderer側Material / Mesh Sliceの区分として維持する。Application Model Assemblyも2026-11-02「AssemblyをUntextured / Textured Modelの独立Sliceに分離し、同一Model内の混在を禁止する」で独立Sliceへ分離するが、Product Configurationの適用有無とShader種別を同一視するものではない。  
**Date:** 2026-10-09
**Scope:** Renderer / Material / Texture Reference / Resource Ownership

### Decision

GLCEでは、Phong系Lightingを使用する3D Meshの描画方式を、Textureを使用しない`untextured_mesh`と、1種類以上のTexture Mapを使用する`textured_mesh`へ分離する。いずれも独立したRender Resource ownership rootとして扱う。

Materialのデータ表現には次の**3つの非opaque value type**を採用し、共通の万能`material_t`や独立した`material_properties_t`は設けない。

- `untextured_material_t`：`ambient`、`diffuse`、`specular`、`shininess`からなるPhong系の基本反射特性を保持する。Untextured Mesh用のMaterial表現であると同時に、Textured Materialの基本反射特性を表す値としても利用する。
- `texture_map_t`：MaterialからTextureを参照するMap単位の値表現。Textureの実体を所有しない。
- `textured_material_t`：基本反射特性とTexture Map参照を組み合わせる値表現。具体的なfield layoutはTextured Mesh実装時に決定する。

Untextured MeshはShader、Geometry Registry、Untextured Material Registryを所有し、Texture RegistryやTexture参照状態を持たない。

Textured MeshはShader、Geometry Registry、Textured Material Registry、Texture Registryを所有する。Diffuse / Specular / NormalのTexture Mapはそれぞれ独立して使用・未使用を選択できるようにする。少なくとも1種類のTexture Mapが存在する構成をTextured Meshが担当し、3種類とも使用しない構成はUntextured Meshが担当する。Textureを使用する7通りの組み合わせを設計上の対応範囲とするが、実装時に7種類のShaderやMeshを要求するものではない。

Material RegistryはMesh種別ごとに独立して所有し、異なるMesh間の共通Registryは作らない。UI MeshにはPhong系Materialを強制せず、既存の直接的なTexture Registry利用を維持する。

Texture Resourceの実体、Resource Name、および登録IDのauthorityはTexture Registryへ置く。一方、Materialが参照するTextureを解放しないという**参照lifetimeとrelease順の成立責任**はApplicationに持たせる。参照中のTextureを解放する前に、Applicationは当該Textureを参照するMaterialの利用を終了させなければならない。

この契約について、generation付きHandle、Reference Counting、Reverse Reference Tracking、Textureの自動解放抑止は導入しない。古いIDが解放後に再利用された場合、Engineがその参照違反を自動検出することは保証しない。

### Context

従来の`lit_mesh`はGeometryの法線を持つが、固定色で描画しており、Material Propertiesの概念とLightingが未実装であった。はじめは`solid_color_mesh`と、Diffuse Textureを持つ`textured_mesh`の二種類を想定した。

しかしMaterialの表現を検討する過程で、`ambient`、`diffuse`、`specular`、`shininess`は単なるColorではなくPhong系の材料特性であり、Textureの有無とは独立した共通の基本値であることが明確になった。

さらに、Diffuse / Specular / Normal Textureを独立して使用する用途があるため、Diffuse TextureをTextured Meshの必須条件とすると、Normalのみ・Specularのみ等の合理的な構成が除外される。

Texture参照のlifetimeについては、Registryにgeneration等のstale-ID検出機構を追加する案を検討したが、GLCEではApplicationがMaterialとTextureの利用関係を把握でき、かつgenerationを導入しても適切な解放順やlifetimeを自動的に保証できるわけではない。

### Rationale

- Textureを使用しないSTL等のGeometryに、不要なTexture IDやTexture Registry依存を持ち込まない。
- Materialの基本反射特性とMap参照をvalueとして表し、内部heap所有やprivate stateを必要としない型をopaque化しない。
- 各Meshの描画方式とResourceのownershipをVertical Slice内へ閉じ、兄弟Mesh間の依存や共有Registryを避ける。
- Texture Mapの種類を一つに固定せず、Diffuse / Specular / Normalの部分的な利用を表現できる。
- Resourceのphysical ownershipをRegistryに置くことと、参照元のrelease順をApplicationが保証することを区別する。
- 今は必要ない自動参照追跡やgeneration managementのstate / validation / API surfaceを先行導入しない。

### Rejected Alternatives

- 全Meshで共通の`material_t`にTexture IDやTexture Nameを持たせる。
  - Untextured Meshにも不要なfieldと状態組合せが生まれる。
- `material_properties_t`を独立した型として保持し、その周囲に`untextured_material_t`をさらに設ける。
  - この段階では基本反射特性とUntextured Materialが同じ概念であり、二重の型を要求する必要がない。
- `solid_color_mesh` / `lit_mesh`の名前を維持する。
  - Diffuse / Specularの反射色やLightingの存在を十分に表さず、Textureの有無による描画方式の違いが不明確になる。
- Textured MeshでDiffuse Textureを必須にする。
  - Specularのみ、Normalのみ等、実用的なMap構成を表せない。
- Diffuse / Specular / Normalの7通りごとに独立したMesh種別を設ける。
  - 同じTexture使用描画方式を組合せごとに不必要に分断する。
- Material間で共通のTexture Registry / Material Registryを共有する。
  - Render Resourceごとの独立ownership domainを曖昧にする。
- generation付きHandleや参照カウントを必須化する。
  - 現段階ではApplicationによる明示lifetime contractで足り、追跡機構を追加する具体的要件がない。generationはstale参照の検出に役立ち得るが、resource lifetime自体を自動で管理する仕組みではない。

### Consequences

- `lit_mesh`は`untextured_mesh`へ改名し、Material Registry / PipelineとPhong系Directional Lightingを導入する。
- まずApplicationから`untextured_material_t`を直接登録し、描画を確認した後にMaterial Configuration Loaderを追加する。
- Material Configuration Fileは当面1ファイル1 Material、sectionなしの`key=value`形式を予定し、具体的format contractはLoader実装時に決める。
- Texture Mapの未使用状態には`INVALID_ID_U16`を用いる方針とし、該当IDをRegistryが発行しないことを保証する。
- `texture_map_t`の具体field、Textured Materialの構造、Mapと反射値の合成、Tangent-space Normal Mapping、Shader Variant、Textureの登録・共有・失敗時rollbackはTextured Mesh実装時に決める。
- MaterialとTextureの参照関係を永続追跡していないことを、Material / Texture releaseの公開contractへ明記する。
- Render Resourceが内部的に利用するShader Headerについて、不要なApplication公開をやめてEngine privateへ移す。

### Revisit Conditions

- Application側での参照追跡や正しいrelease順の保証が、具体的な利用規模や動的更新要件によって実用的でなくなった場合。
- runtimeのhot reload、streaming、texture eviction、cross-owner sharing等が必要になった場合。
- stale handleのautomatic detectionが明確なAPI safety requirementとなった場合。
- Phong以外のmaterial / shading modelが導入され、基本反射特性の共有範囲やMesh種別を再定義する合理的理由が生じた場合。

### Related Documents

- `design_notes.md` — Material and Mesh Rendering Architecture
- `glce_near_term_todo.md` — Untextured Mesh Material / Lighting Implementation

---

## Decision: Untextured Material ConfigurationはDiffuseのみを必須とし、その他の反射特性にデフォルト値を適用する

**Status:** Accepted（Configurationの値とDefault仕様は維持）  
**Update (2026-11-24):** Materialの実装名称は`phong_material_t`、`phong_material_config_loader`等へ変更済み。以下の`untextured_material_*`という表記は当時の名称であり、ConfigurationのRequired / Optional / Default仕様を変更するものではない。  
**Date:** 2026-10-13  
**Scope:** Untextured Material / Configuration Format / Default Values / Lighting

### Decision

Untextured Material Configuration Fileでは、`diffuse`のみを必須fieldとし、`ambient`、`specular`、`shininess`をOptional Fieldとする。

| Field | Requirement | Default |
|---|---|---|
| `diffuse` | Required | なし |
| `ambient` | Optional | `diffuse * 0.1f` |
| `specular` | Optional | `(0.0f, 0.0f, 0.0f)` |
| `shininess` | Optional | `32.0f` |

Optional Fieldのデフォルト値は`untextured_material_config_loader`がConfiguration Fileの読み込み時に適用する。

`untextured_material_config_t`および`untextured_material_t`には未設定状態を導入せず、常に4つのfieldが確定した完全なvalueとして扱う。

明示的に指定された値はデフォルト値で上書きしない。特に`ambient`、`specular`、`shininess`のゼロ値は、未設定を表すsentinelとして扱わない。

`specular`と`shininess`の指定は相互に独立させる。

- `specular`のみ指定した場合、`shininess`にはデフォルト値を使用する。
- `shininess`のみ指定した場合、`specular`にはデフォルト値を使用する。
- 両方を省略した場合、鏡面反射係数はゼロとなり、初期状態ではSpecularによる描画寄与を持たない。

このOptional仕様はExternal Material Configuration Formatの契約であり、Applicationが直接構築する`untextured_material_t`にOptional Fieldや暗黙のデフォルト処理を要求するものではない。

### Context

GLCEでは、Textureを使用しない3D Geometryの描画に向けて、`untextured_material_t`へPhong系の反射特性である`ambient`、`diffuse`、`specular`、`shininess`を導入した。

Material Registry、Material Pipeline、Material Config Loaderを実装した段階では、Configuration Fileに4つのfieldをすべて記述する仕様としていた。

その後、一般的なSTLビューワに適したLightingを検討した結果、STLの主要な表示目的はMaterialの写実的な再現ではなく、Geometryの形状や面の向きを把握しやすく表示することであると整理した。

この用途ではDiffuseを主体とするマットな描画が基本となり、Specularによる光沢は必ずしも必要ではない。

また、Ambientは直接光が届かない面の視認性を改善するために有用であるが、通常のMaterial設定ごとにAmbient反射係数を明示的に記述することは煩雑である。

そのため、Materialの表現能力を維持しながら、Configuration Fileの必須項目を削減する方針を採用した。

### Rationale

#### Diffuseのみを必須とする

Diffuseは、Materialの基本色とDirectional Lightによる拡散反射を定義する。一般的なSTL表示では、Diffuseを指定すれば基本的なMaterialとして成立する。

一方、Ambient、Specular、Shininessは描画の補助的な特性として扱えるため、すべてのConfiguration Fileに明示的な指定を要求する必要はない。

#### Ambientのデフォルト値をDiffuseから導出する

Ambientのデフォルト値は、固定のRGB値ではなく`diffuse * 0.1f`とする。

これにより、Materialの基本色に応じたAmbient反射係数を生成できる。例えば、赤いMaterialには赤系のAmbient反射係数が生成され、暗部においても基本色との関係を維持できる。

この`0.1f`はConfiguration FileでAmbientが省略された場合のデフォルト値生成係数であり、Shaderへ固定の`ambient_strength`を導入するものではない。

Ambient Lightそのものの色や強度、Directional Lightとの関係は別の責務として扱う。Ambient Lightの具体的な設計を、このDefault Value Decisionによって確定しない。

#### Specularをデフォルトで無効にする

Specularのデフォルト値をゼロとすることで、通常のSTL表示では光沢のないマットな外観を基本とする。光沢が必要なMaterialでは、Configuration FileでSpecularを明示的に指定できる。

これにより、単純なGeometry表示を優先しながら、Materialの表現能力を制限しない。

#### Shininessへ独立したデフォルト値を与える

Shininessのデフォルト値を`32.0f`とする。Specularがゼロの場合、Shininessは描画結果へ寄与しない。一方、Specularのみを指定した場合には、Shininessの追加設定なしで光沢を使用できる。

SpecularとShininessを必須の組として扱わないことで、Configuration Formatに不要なfield間依存を導入しない。

#### Optional処理をLoaderに閉じる

External Configuration File上の未指定状態は、Loaderによる解析とデフォルト値の補完によって解決する。

Loaderが成功した後の`untextured_material_config_t`には、すべてのfieldについて確定した値が格納される。Material Pipeline、Material Registry、Shaderは、Configuration Fileでどのfieldが省略されたかを意識する必要がない。

この構造により、External Trust BoundaryにおけるConfigurationの解釈と、Engine内部のMaterial表現を分離できる。

### Rejected Alternatives

- 4つのMaterial Fieldをすべて必須とする。
  - 通常のSTL表示では不要なSpecularやShininessの記述まで要求することになる。
- Ambientのデフォルト値を固定のRGB値とする。
  - MaterialのDiffuse Colorと無関係なAmbient Colorになり得るため、基本色から導出する方式を採用する。
- Optional Fieldの未設定状態を`untextured_material_t`へ持ち込む。
  - Materialの利用側で未設定判定やデフォルト補完が必要となり、完成済みvalueの契約が複雑になる。
- ゼロ値を未設定のsentinelとして扱う。
  - 明示的に反射係数をゼロへ設定する有効な操作と区別できない。
- SpecularとShininessを必須の組として扱う。
  - Specularだけを指定したい場合にもShininessの記述を要求し、デフォルト値の利点が失われる。

### Consequences

- `untextured_material_config_loader`のRequired Field判定を変更し、`diffuse`のみを必須とする。
- Optional Fieldが存在する場合は従来どおりParsingとSemantic Validationを実施する。
- Optional Fieldが存在しない場合は、定義済みデフォルト値を適用する。
- Required / Optionalの区別、重複Keyの禁止、Unsupported Keyの拒否など、External Format固有の規則はLoaderが管理する。
- 完成したConfigurationについては、引き続き`untextured_material_config_is_valid()`によるCanonical Validationを行う。
- `untextured_material_t`の4つのfield、およびそのCanonical Validityを変更しない。
- Loader HeaderのUntextured Material Configuration Format、Supported Keys、Required Field、Default Values、Exampleを新仕様に更新する。
- ShaderにおけるAmbient / Diffuse / Specularの計算方式、Ambient Lightの所有者と操作Interface、およびShininessがゼロの場合の具体的な描画semanticsは、Lighting実装の継続作業で確認・確定する。

### Revisit Conditions

- STLビューワ以外の用途が主要となり、Materialのデフォルト特性を変更する合理的な要求が生じた場合。
- Ambient LightやEnvironment Lightingの正式導入に伴い、Ambient反射係数のデフォルト値を再評価する必要が生じた場合。
- MaterialのShader ModelがPhong系から変更され、Ambient / Diffuse / Specular / Shininessというfield構成そのものを再検討する場合。
- Configuration Fileの用途が拡大し、Material Presetや継承、複数Materialの定義など、現在とは異なるデフォルト解決方式が必要になった場合。

### Related Documents

- `design_decisions.md` — Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する
- `design_notes.md` — Material and Mesh Rendering Architecture
- `glce_near_term_todo.md` — Untextured Mesh Material / Lighting Completion
- `untextured_material_config_loader.h` — Untextured Material Configuration Format

---

## Decision: Ambient LightとDirectional Lightを独立したLight Valueとして扱う

**Date:** 2026-10-14  
**Status:** Accepted / Partially Superseded（Light Value仕様は維持。Ownerを2026-11-13にSceneへ移管）  
**Update (2026-11-13):** 2つの独立したLight Value、各Initializer / Validator、Phong LightingのSemanticsは維持する。所有者だけを更新し、現行Sample RobotではSceneが`directional_light_t`と`ambient_light_t`を保持・初期化し、`draw()`でRenderer Frontendへ渡す。下記の「Applicationが各Lightを1つ保持」は当時の実装履歴であり、Scene共通の現行Ownership Contractではない。STL ViewerにおけるLightの実装は同Sceneの独立化時に確定する。

**Scope:** Engine Light / Untextured Mesh Lighting / Application State

### Decision

Untextured MeshのLightingでは、Ambient LightとDirectional Lightを独立したLight Dataとして扱う。

- `directional_light_t`はDirection（World Space）、Color、Intensityを保持する。Directionは物体表面から光源へ向かう向きを表し、初期化時に正規化する。
- `ambient_light_t`はColor、Intensityを保持する。特定のDirectionを持たず、Directional LightのColor / Intensityを借用しない。
- 双方は独立した非opaque value typeとし、それぞれInitializerとValidatorを設ける。
- ColorはRGB各成分について有限な`0.0f`〜`1.0f`、Intensityは有限な`0.0f`以上の値とする。Directional LightのDirectionには非零を要求する。
- 現段階ではApplicationが各Lightを1つ保持し、Rendererへの更新時に渡す。LightごとのRegistry、汎用Light System、複数LightのContainerは導入しない。
- Lightの値と`untextured_material_t`の反射係数を分離する。Material Ambientは環境光の反射係数であり、Ambient Light Intensityとは異なる。

### Context and Rationale

Diffuseは面のNormalとDirectional Lightとの向きの関係を表すため、方向を持つLightが必要となる。一方、直接光が届かない面の視認性を確保するAmbientは方向を持たない簡易的な環境光として表現できる。

AmbientをDirectional LightのIntensityから導出すると、直接光の明るさと暗部の明るさを独立して調整できない。STL Viewerでは形状の視認性を優先したいことから、両LightのColor / Intensityを独立させた。

また、現在必要なのは2種類のLight ValueをRendererへ渡すことだけであり、Light一般のRegistry / Lifecycle / Systemを構築する実需要はない。現在の一種類一要素という構成も、産業・ロボット・Embedded向けの将来要件を確認するまでの実装上の制約であり、普遍的な光源数上限の規定ではない。

### Considered Alternatives

- AmbientにDirectional LightのColor / Intensityを共用させる：Light Stateは小さくなるが、暗部と直接光を独立して調整できないため不採用。
- 先に全種類共通のLight Registry / Light Systemを作る：現行要件を超える責務とResource管理を先取りするため採用しない。
- 複数Light Sourceを最初からArrayで管理する：具体的なLight数、Shader転送方式、GPU上限の要件が固まるまで先行導入しない。

### Revisit Conditions

Spot Light、複数Directional Light、複数の同一種Light、Light Animation / External Control、SceneのLighting構成管理が具体的に必要になった場合は、State Owner、数の制約、Shaderへの転送方法を再検討する。その際もMaterial反射係数とScene Lightの分離を出発点とする。

---

## Decision: Untextured MeshのPhong LightingをView Spaceで計算し、Ambient・Diffuse・Specularを加算する

**Date:** 2026-10-14  
**Status:** Accepted / Implemented  
**Scope:** Untextured Mesh Shader / Material / Coordinate Space / Lighting Semantics

### Decision

Untextured MeshのFragment Shaderは、Ambient、Diffuse、Specularの3つの反射成分を計算し、加算して最終RGB Colorを求める。Shader ModelにはPhong Reflection Modelを採用する。

- **Ambient**：`material.ambient * ambient_light.color * ambient_light.intensity`。Normal、Light Direction、View Directionによらない。
- **Diffuse**：`material.diffuse * directional_light.color * directional_light.intensity * max(dot(N, L), 0)`。`N`と`L`は正規化されたView SpaceのNormalと物体表面から光源へ向かう方向である。
- **Specular**：`material.specular * directional_light.color * directional_light.intensity * pow(max(dot(R, V), 0), shininess)`。`R = reflect(-L, N)`、`V = normalize(-view_position)`とする。ただし、`dot(N, L) <= 0`または`shininess <= 0`の場合はSpecularの寄与をゼロとする。
- SpecularはDirectional Lightからの光に対して計算する。Ambient Lightの色や強度をSpecularへ混ぜない。
- `shininess == 0.0f`はSpecular無効を意味する。正値の`shininess`でもMaterial Specular Colorがゼロならハイライトは現れない。
- Vertex ShaderはView Spaceへ変換したPosition (`view_position`) とNormal (`view_normal`) をFragment Shaderへ渡す。Directional Light DirectionはApplication Renderer側でWorld SpaceからView Spaceへ変換してShaderへ設定する。
- View SpaceではCameraが原点にあるため、Fragment ShaderでCamera World Positionの追加Uniformを要求しない。
- Normal変換は当面、Model MatrixのX/Y/ZのScalingが均等であることを前提とする。非均等Scalingへの対応は別判断とする。

### Context and Rationale

従来のDiffuse-only表示では、光が当たらない面が黒くなり、STL形状の把握が難しい。また、Materialが保持していたAmbient、Specular、ShininessのFieldが描画計算に利用されなかった。

Ambientを追加して暗部に一定の明るさを残し、SpecularとShininessで必要に応じた光沢を表現する。Viewerの基本MaterialではSpecularをゼロとして、形状認識に適したマット表示を維持する。

SpecularにはCameraから見た方向と反射方向が必要になる。既存のView Matrix更新機構を再利用できるため、Fragment PositionとLight Directionを同じView Spaceへ揃えた。カメラ位置Uniformを新規導入したり、`view_dirty`へLight更新を結び付け直したりしない。Light Color / Intensityの更新はCamera View Matrixの変更有無と独立した処理とする。

`shininess == 0`の場合に`pow(x, 0)`の結果に描画Semanticsを依存させると、意図しない全方向への反射や`pow(0, 0)`の問題につながる。そのため、Specularを計算しない規則を明示した。また、光源が面の裏側にある場合のSpecularを抑制することで、Viewerにおける直感的な描画を優先した。

Material Configurationの`ambient`省略時のデフォルト`diffuse * 0.1f`、`specular = (0,0,0)`、`shininess = 32.0f`は、既存の「Untextured Material ConfigurationはDiffuseのみを必須とし、その他の反射特性にデフォルト値を適用する」Decisionに従う。今回のShader Semantics確定によって、Config Defaultの値を変更していない。

### Considered Alternatives

- Diffuse-onlyの維持：Materialの3つのFieldが実描画に寄与せず、暗部の視認性や光沢表示に制約があるため不採用。
- AmbientとDirectional Lightの同一強度化：別Decisionにより、それぞれ独立したLight Valueを採用。
- Specularで光源の裏面判定を省く：表面に直接光がない場合にもハイライトが生じ得るため採用しない。
- `shininess == 0`を通常の`pow(x, 0)`へ任せる：意図した無効化Semanticsを保証しないため採用しない。
- World SpaceでCamera Position Uniformを渡す：実装可能だが、既存View Matrixを利用したView Space方式の方が現構成で追加Stateを必要としないため採用しない。

### Verification and Limits

2026-10-14、ペンギンSTLを静止表示・Model Matrixで回転させた描画を通じて、Ambient、Diffuse、Specularの効果の変化を確認した。これは基本機能の動作確認であり、すべての数値境界・異常入力・GPU環境について網羅的なRegression Testが完了したことを意味しない。

非均等Scaling、Gamma / Linear Color Space、HDR / Saturation、Spot Light、複数Light Sourceは今回のLighting Decisionの対象外とする。

### References

- `design_notes.md` — Material and Mesh Rendering Architecture
- `untextured_material_config_loader.h` — Untextured Material Configuration Format
- `directional_light.h` / `ambient_light.h` — Light Value API


---

## Decision: Renderer専用ResourceをRenderer Domainへ統合し、Range AllocatorをMemory Domainへ移動する

**Status:** Partially Superseded（Directory統合は実装済み。Resource Domainの将来の配置方針を変更。Range Allocatorの移動は維持）  
**Update (2026-11-29):** Range AllocatorのMemory Domainへの配置は維持するが、現行の配置は`engine/memory/gpu_allocators/range_allocator/`へ変更した。以下の`low_level_allocators`への配置は当時の履歴とする。2026-11-29「Memory DomainをCPU Allocator・GPU Allocator・Low-level Allocatorに分離する」を参照する。  
**Update (2026-11-26):** 当時のDirectory統合は実装済みであり、現行SourceもRenderer配下のResource Domainを維持している。一方、Resource DomainをSystemsから独立させる方向を決定した。実際の移動はText Rendering完了後とし、GPU依存Moduleを含む最終配置・Ownershipは別途設計する。2026-11-26「Resource DomainをSystemsから独立させる」を参照する。  
**Date:** 2026-10-15  
**Scope:** Renderer / Resource Domain / Directory Architecture / Memory Range Allocation

### Decision

従来の`engine/resource/`と`engine/systems/renderer/resources/`という二つのResource配置を統合し、**Renderer用途のResource表現・生成・登録・管理を`engine/systems/renderer/resources/`配下へ集約する**。

- `engine/resource/`にあるCPU Geometry、CPU Texture Resource、Resource Core、Loader、Geometry Conversion等をRenderer側Resource Domainへ移す。
- `renderer/resource_registries/`および`renderer/resource_pipelines/`も`renderer/resources/`配下へ移し、既存Shader、Material、GPU Texture、VBO Manager等と一つのResource Domainにまとめる。
- この移行が完了した時点で従来の`engine/resource/`を廃止する。
- `renderer/resources/allocators/range_allocator`は`engine/memory/low_level_allocators/range_allocator`へ移す。
- `engine/core/geometry_primitive`等のRenderer非依存な幾何PrimitiveやMath機能はResource移動の対象にしない。

このDecisionは**配置と責務領域の決定**であり、Shader、Registry、Pipeline、CPU/GPU Resourceの既存の公開APIやOwnershipをDirectory移動だけで再定義するものではない。Renderer FrontendへのOwnership移管は別Decisionに従い、独立した後続Workで行う。

### Context

これまでResourceは、おおむねCPU Resourceを`engine/resource`、GPU側ResourceやShaderを`renderer/resources`として分けていた。しかし、Resource PipelineはCPU側のLoad / CreateとGPU Uploadをまたぎ、RegistryもCPUとGPUのResourceを一体で所有する。Materialや新しいMesh / ModelもCPU/GPUの単純な二分法だけでは自然な置き場所を決められない。

また、`range_allocator`は現状GPU Buffer用として使われるものの、実GPU Buffer Object、base pointer、GPU APIやPixel / Vertex Dataの実体を所有せず、byte offsetの論理的なRange割当を担当している。そのAllocation Mechanismは`vbo_manager`のGPU Resource Managementとは別の責務である。

将来Collision / Physicsが必要になった場合にも、Renderer側GeometryをそのままCollisionのAuthorityとする必要はない。Renderer非依存のPrimitive / Intersection処理を共通基盤とし、Rendererは必要に応じてそれらを利用する構造が考えられる。

### Rationale

- CPU/GPUの保存先ではなく、Renderer用途ResourceのLifecycle / Identity / Consumptionというまとまった責務でResource Domainを説明できる。
- CPU Geometry・Material・Mesh・Model・Shader・Registry・Pipelineが同一Renderer Domain内に置かれ、同じResourceの管理責務を複数のトップレベル領域へ分割せずに済む。
- ShaderやGPU Textureが参照するRenderer Backendも同じRenderer System内にあり、Directory上のCross-domain Dependencyを減らせる。
- Range Allocation MechanismをMemory Domainに置き、GPU Buffer自体のOwnerであるVBO Managerとの区別を明確にできる。
- 旧Resource APIの移動と、後続Frontend移行でのOwnership再設計を別Workにすることで、回帰の原因を切り分けやすい。

### Considered Alternatives

- `engine/resource`へRenderer側Shader / Registry / Pipelineまで集約する。
  - General-purpose Resource Domainとして発展させやすいが、GPU依存を持つShader / TextureからRenderer BackendへのCross-domain Dependencyが増える。現時点のResource群の主目的はRendererにあるため採用しない。
- CPU/GPUの従来の二分割を維持する。
  - Resource TransactionとRegistry Ownershipが境界を横断し、Mesh / Modelの所属が曖昧なままとなる。
- `range_allocator`をGPU Buffer用という理由だけでRenderer内部へ残す。
  - GPU API操作を担当しない論理range管理の責務が配置から読み取りにくい。
- Renderer外のPhysics / Collisionの将来需要を理由として、現時点で共通Model / Scene Resource Domainを構築する。
  - 要件未確定の共通Authorityを先行導入することになり、現在のRenderer目的のModel設計を複雑化する。

### Consequences

- `renderer/resources/`はCPU Resource限定でもGPU Resource限定でもなく、**Rendererに属するResource全般のDomain**となる。
- Geometry CPU ResourceのOwned Vertex、Texture CPU / GPU ResourceのAuthority、Registry登録時のOwnership Commitなど、既存の内部Contractは配置変更だけでは変えない。
- `engine/memory/low_level_allocators/range_allocator`は論理Rangeのallocation / freeを提供する。GPU Bufferの生成・転送・破棄は引き続きRenderer内のVBO Manager / Backendが担う。
- 本DecisionのMemory Domain拡張はGPU Memory ObjectのOwnershipをMemory Domainに移すことを意味しない。既存のCPU allocation-level validation trust rootはそのまま維持する。
- Directory移動後のHeader、Build、Doxygen、設計文書の参照を整合させる。

### Revisit Conditions

- Renderer外で独立して所有・利用すべきAsset / Resource群が実装され、共通Resource Domainが実際に必要となった場合。
- Collision / Physics / Simulation等が同じ幾何データのAuthorityを共有する具体的要件を持つようになった場合。
- Range AllocationがMemory Domainより独立した汎用Resource Handle / Interval Domainへ属すると判断できる用途が増えた場合。

### Related Documents

- `glce_near_term_todo.md` — Renderer Resource Directory Consolidation
- `design_notes.md` — Renderer Resource Domain and Frontend Migration
- `memory_model.md`

---

## Decision: Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする

**Status:** Superseded（FrontendによるShader / Registryの直接所有とRender Resource全面廃止という構造を変更。Frontend全体Owner / Stateless Mesh Rendererは維持）  
**Superseded by:** 2026-10-19「Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する」  
**Date:** 2026-10-15  
**Scope:** Renderer Frontend / Ownership / Mesh Renderer / Resource Pipeline / API Boundary

### Decision

Renderer Frontendが、Renderer Backend Contextと、描画種別ごとに必要なShaderおよびRegistry群を**直接かつ長寿命に所有する**構造へ移行する。

- `renderer_frontend`はRenderer ResourceのLifecycle、Import / Release APIの入口、Render Packet処理と描画のOrchestrationを担当する。
- `mesh_renderers`はShader種別ごとの**StatelessなDraw Operation Module**とする。Shader / Registry等をOperation中にBorrowして描画を実行し、内部のPersistent StateやOwned Resourceを持たない。
- Mesh RendererはUniform設定、描画時のResource解決、BackendへのDraw要求等を扱うが、Resource Import / Releaseを担当しない。
- FrontendのImport APIは既存のStateless Resource Pipelineへ具体的なLoad / Create / GPU Upload / Registerを委譲する。Registryは登録後のResource Identity / Ownershipを維持する。
- ReleaseはFrontendを受付境界とし、Registry等の既存解放経路を利用する。
- 新しい`resource_set`等のOwnership Wrapper Objectは設けず、Frontendが各Shader / Registryを直接所有する。
- 新しいStateless Importerモジュール群は**今は作らない**。FrontendのImport / Releaseを実装して必要性が明確になった場合に分離する。
- 現行`render_resources`のImport / ReleaseはFrontend移行と同時に撤去し、OwnershipとDraw機能を新しい担当へ移管した後、旧`render_resources`自体を廃止する。`application_renderer`も不要なFacade / Compositionを整理する。

個々のShader / Registry間の独立性は維持し、共通の万能Material Registry、Mesh Registry、Resource Set Object等の導入を要求しない。

### Context

2026-09-12にはTopology別`render_resource`をShader / RegistryのOwnership Rootとして採用し、Import / Release / Drawを同一Objectに集約した。これは当時ApplicationへShader / Registry管理を露出させないために有効だった。

その後、新しく`renderer_frontend`、`xxx_mesh_t`、Model、Render Packetを導入する計画を進める中で、`render_resource`はResourceを所有する側面と、描画を実行する側面を兼ねていることが明確になった。

`mesh_renderer`という名称を採用する場合、そこへImport / Releaseを残すと、Resource Lifecycleと描画実行が再び混在する。また、各Render ResourceとFrontendの間にResource Set的なObjectを追加すると長寿命Ownerが余分に一層増える。現段階のShader / Registry数なら、Frontendによる直接所有の方が実装とOwnership Relationを追いやすいと判断した。

### Rationale

- Shader / Registryの長寿命OwnerをRenderer Frontend一箇所として見通しよく管理できる。
- Resource ImportのTransaction Responsibilityを既存Pipelineに維持し、Frontendに詳細処理を複製しない。
- Mesh RendererはDrawだけを担当するため、状態・Construction / Destruction・内部Ownershipを持たずに済む。
- Import / ReleaseとDrawを明確なAPI Boundaryへ分離できる。
- 既存RegistryのRegistration Commitと独立Vertical SliceのResource管理を維持できる。
- Resource SetやImporter等の追加のForwarding / Ownership層を設けず、実需要が現れた段階で抽出できる。

### Considered Alternatives

- 従来のTopology別Render ResourceをOwnership Rootとして残す。
  - Frontend導入後もImport / Release / Drawが同一Objectへ混在し、StatelessなMesh Rendererへ描画責務を分離する狙いと合わない。
- Stateless Mesh RendererにImport / Releaseも担当させる。
  - 「描画を実行する」という責務と、Resource Lifecycle / Registry Mutationが混在する。
- `xxx_mesh_resource_set_t`等の中間Stateful Ownerを新設する。
  - Vertical SliceごとのOwnershipを局所化できるが、今回の規模ではFrontendとの間に別Object Lifecycleが増え、構成が複雑になる。
- Renderer FrontendへImport / Releaseの具体的なLoad / Upload / Registration処理をすべて埋め込む。
  - 既存PipelineのOrchestrationを重複実装し、Frontendの責務が過大になる。
- 直ちにStateless Importer Layerを新設する。
  - 現在のPipelineと単純Forwardingになる可能性があり、Mesh / Modelの具体的Import Semanticsも未確定なので保留する。

### Consequences

- Renderer FrontendのConstructor / Destructorは複数Shader / RegistryとBackend Contextを整合した順序で生成・破棄する。特にRegistry / GPU Resourceが参照するShaderやBackend Contextを先に解放しない。
- 旧`render_resources`をOwnership Rootとする2026-09-12のDecisionは、**採用したTarget Architectureとしては本Decisionに置き換わる**。旧Sourceは移行が完了するまで歴史的Implementationとして残る。
- 2026-09-12「Backend ContextはRender Resourceがborrowする」Decisionの**Backend Contextを個別Resourceが所有しない／長寿命Ownerが支える**という原則は維持するが、Borrow関係の具体的なOwnerは移行後のFrontend / Shader / GPU Resource構造へ更新する。
- 2026-09-12「Resource Pipelineはstateless orchestrationとして維持する」DecisionのStateless / Temporary Ownershipは維持し、Pipelineへ渡す長寿命Shader / RegistryのOwnerだけをFrontendへ変更する。
- 2026-10-09「Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する」DecisionのMaterial Value・Vertical Slice・Texture Lifetime Contractは維持する。Render ResourceがShader / Registryを所有するとの記述だけを新Targetに合わせて置き換える。
- Material / Texture、Geometry / Material等のReference Lifetime保証は既存Contractを維持し、MeshやFrontendの導入だけでReference CountingやGeneration付きHandleを追加しない。
- ApplicationのResult Conversion、FrontendのOutput Contract / Validation、State Update、既存描画と同等のDrawを実装・Review時に確認する。

### Revisit Conditions

- Frontendが多数の独立Resource集合を管理し、Construction / DestructionやLifetimeの局所性を分ける明確な必要が生じた場合。
- FrontendにImport / Release APIが増大し、独立したStateless Importer / Resource Orchestratorの方が見通しがよくなる場合。
- Resource Streaming、Hot Reload、GPU Residency等によりResource LifetimeとFrontend Lifetimeを再定義する必要が生じた場合。
- Render Packetの実装結果からStateless Mesh Rendererという分割が不適切と判明した場合。

### Related Documents

- `glce_near_term_todo.md` — Renderer Frontend / Model / Mesh / Frame Allocator Integration
- `design_notes.md` — Renderer Resource Domain and Frontend Migration

---

## Decision: MeshはShader別Value Typeとし、当面ModelがCoordinateを所有する

**Status:** Accepted（Mesh Value Typeの判断を維持。Model関連Moduleの最終配置は2026-10-27 Decisionで更新）  
**Update (2026-10-27):** MeshをShader別Value Typeとする判断は維持。ModelをRenderer / Engine内に置く暫定配置は、2026-10-27「Application–Engine間の描画InterfaceをMesh単位とし、Model概念をEngine全体から分離する」でTargetを更新した。
**Date:** 2026-10-15  
**Scope:** Mesh / Model / Resource Reference / Coordinate Ownership / Future Spatial Boundary

### Decision

- `untextured_mesh_t`や`ui_mesh_t`等、Shader / Rendering Vertical Sliceごとに独立した`xxx_mesh_t`を設け、**非opaque Value Type**とする。
- Meshは描画対象に必要なRegistry Resourceの**非所有参照の組合せ**を表し、Geometry / Material / Textureの実体およびそれらのRegistration IdentityのAuthorityを持たない。
- Meshは自分自身の配置姿勢とResourceの組合せを同一視しない。Model Matrix / Coordinateの管理をMeshに一律に組み込まず、Model側でのBindingを検討する。
- 今回構築するModelは複数のMesh参照とCoordinate配列を管理し、**当面Model自身がCoordinate Storage / LifetimeのOwner**となる。
- ModelのCoordinateはPenguin全体姿勢とBody / Head / Wing等の部位姿勢を表すために利用する。親子関係、Indexの保持場所、Local / Worldの具体SemanticsはModel実装時に確定する。
- Scene / Spatial SystemをRendererと同格に設け、BridgeでCoordinateをRendererへ提供する構想は将来の再検討候補とし、今回のWorkでは導入しない。

### Context

Shader別Meshを導入する際、既存`untextured_mesh_render_resource_draw()`等ではGeometry IDとMaterial ID（またはTexture ID）をDraw時に渡していた。Meshはそれらの組み合わせをひとつの描画要素として表現する自然なValue Objectとなる。

他方、ModelへCoordinate Arrayを持たせると、将来Physics / CollisionがRenderer内のModelをCoordinate Authorityとして参照しなければならない可能性がある。Rendererと同格のSpatial SystemとBridgeを設ける構想も検討したが、現段階ではCollision / Physicsを実装せず、Penguinの部位操作とSpot Lightへの発展をまず検証したい。そのため、早期のSubsystemとBridge導入は行わず、当面はRenderer ModelにCoordinateを持たせる判断とした。

### Rationale

- Meshが小さなResource参照の組み合わせである現要件に、Heap OwnershipやOpaque Object Lifecycleを強制せずに済む。
- Shader別の型によって、UI MeshにPhong Materialを要求する等の不要なCross-slice共通状態を避けられる。
- Resource OwnershipをRegistryへ残し、MeshがResourceの解放順序や実体Ownerを重複管理しない。
- MeshのResource Compositionと、Model内のCoordinate / Placementを分離して設計できる。
- 当面のModelに必要な部位別Transformを、別Scene / Spatial SystemやBridgeを先行実装せずに成立させられる。
- 将来独立したCoordinate Authorityが必要になれば、描画Resourceの構成とCoordinateのAuthorityを別境界へ切り出す余地がある。

### Alternatives and Open Design Details

- **ID参照とBorrowed Pointer参照：未決定。** Pointer BorrowはRegistry Lookupを一部省略できるが、Lifetime / address stabilityを強く要求する。既存Geometry描画はGPU Draw RangeをRegistryから解決する必要があり、CPU Geometry Pointerだけでは完全なDraw情報を得られない。この比較を行ってからField型を決める。
- Mesh Identity用の独立Registry / Stable ID：具体的な需要が確定していないため、今回のValue Type採用だけを理由に先行導入しない。
- Model内のMesh配置方式：種別別配列、Tagged Entry等は未確定。Mesh参照とCoordinate IndexをどのObject / Entryが持つかも未確定。
- CoordinateのLocal / World、親子Transform、Pivot、Transform Cache、Model Instance化：今回のPenguin操作に必要なContractから決定し、汎用Scene Graphは先行導入しない。

### Consequences

- Mesh Value TypeのValidator / Initializer、Borrow / ID Contractは具体的Field選択後に設計する。
- Geometry / Material / TextureのResource IdentityとOwnershipは引き続き既存Registryに属する。MeshやModelから参照する間のResource Lifetime / Release Orderを明文化する。
- ModelのCoordinateは当面Renderer内部のModelが保持するが、独立Scene / Spatial Systemへ一方向に抽出することも将来案として残す。
- 今回の実装検証は分割Penguin、部位AABB、頭部Keyboard操作、異種UI Mesh、Render Packet経路を対象とする。Collision / Physicsは実装しない。

### Revisit Conditions

- Physics / Collision / Animation等がRendererから独立してPosition / OrientationのAuthorityを必要とした場合。
- 同じMesh構成を持つ多数のModel InstanceでCoordinateだけを分ける具体的要件が生じた場合。
- Model内のCoordinate Ownershipにより、Renderer外部のLight / Simulation等との情報共有が複雑化した場合。

### Related Documents

- `glce_near_term_todo.md` — Renderer Frontend / Model / Mesh / Frame Allocator Integration
- `design_notes.md` — Renderer Resource Domain and Frontend Migration / Material and Mesh Rendering Architecture

---

## Decision: Renderer Resource Directory Consolidationの実装完了とResource Core廃止に伴うResult Domain再編

**Status:** Partially Superseded（Directory統合・Result Domain再編の実装履歴。Texture型の配置と将来のResource Domain配置を更新）  
**Update (2026-11-29):** 項目3およびDirectory図の`range_allocator`は、現在`engine/memory/gpu_allocators/range_allocator/`に配置している。旧配置は当時の履歴とする。2026-11-29のMemory Domain分離Decisionを参照する。  
**Update (2026-11-26):** 項目9のTexture Filter / Wrap設定型とValidatorは`renderer_backend/core/renderer_backend_texture_types.h/.c`へ移し、GPU Formatとともに`texture_gpu_config_t`として整理した。CPU側は`texture_cpu_pixel_layout_t`を`resources/textures/core/texture_cpu_resource_types.h/.c`へ置く。旧`texture_resource_info_t`は廃止した。Resource DomainのSystemsからの独立化はText Rendering完了後に行う。2026-11-26のTexture表現分離およびResource Domain独立のDecisionを参照する。旧Resource Core廃止とResult Domain分離は維持する。  
**Date:** 2026-10-15  
**Scope:** Renderer Resource / Directory Architecture / Geometry・Loader・Texture Result / Migration History

### Decision

2026-10-15「Renderer専用ResourceをRenderer Domainへ統合し、Range AllocatorをMemory Domainへ移動する」の**配置判断を実装した**。加えて、実際のDirectory Consolidationで旧`Resource Core`の共通Result型の必要性を再検討し、次の追加判断を採用した。

1. 旧`engine/resource/`のうちRenderer用途のGeometry、Texture CPU Resource、Loader、Geometry Conversion等を、`engine/systems/renderer/resources/`配下へ移す。旧`engine/resource/`は廃止する。
2. 既存のResource Registry、Resource Pipeline、Shader、Material、GPU Texture、Buffer Manager等もRenderer Resource Domainの下へ整理する。
3. GPU用VBOと組み合わせていた`range_allocator`は、GPU API / GPU BufferそのもののOwnerではなく、offset / range allocation mechanismであるため、`engine/memory/low_level_allocators/range_allocator/`へ移す。
4. `engine/core/geometry_primitive/`のRenderer非依存なPrimitiveは、Renderer Domainへ移さない。
5. 旧`Resource Core`を廃止し、共通`resource_result_t`を廃止する。従来の共通Resultの使用箇所を**Geometry / Loader / Texture各Domainが所有するResult型**に再編する。
6. `resources/`自体には共通Result型を強制しない。これはRenderer用途の複数のResource関連Moduleを束ねる配置領域であって、各Module固有のError Semanticsを代行する単一のSemantic Ownerではない。
7. `resource_pipeline_result_t`、`resource_registry_result_t`、`render_resource_result_t`など、独立した既存DomainのResult型は維持する。
8. 今回の再編では、現行`render_resources`による長寿命Shader / Registry Ownership、Stateless PipelineのImport、RegistryへのOwnership Commit、`application_renderer`の位置付けを変更しない。Renderer Frontendへの移管は別Decision／後続R3で実施する。
9. `texture_min_filter_config_t`、`texture_mag_filter_config_t`、`texture_wrap_config_t`およびそのValidatorは、Texture Resource固有のMetadataではなくRenderer BackendとTexture Resourceが共有する設定契約であるため、`renderer/core/renderer_types.h`および対応する`.c`に配置する。`texture_resource_info_t`のSemantic Ownerである`resources/textures/core`とは分離する。

実装済みの主要な構造は次のとおり（`renderer/resources/`以下は複数形の実Directory名を表す）。

```text
engine/
├─ core/geometry_primitive/                  # Renderer非依存Primitive
├─ memory/low_level_allocators/
│   └─ range_allocator/                     # logical byte range
└─ systems/renderer/
    ├─ core/                                # BackendとResourceが共有する型・設定契約
    ├─ renderer_backend/
    ├─ render_resources/                    # 現行Ownership Root。後続R3で再編
    └─ resources/
        ├─ buffer_managers/
        ├─ geometries/
        │   ├─ core/                         # geometry_result_t等
        │   └─ conversion/
        ├─ loaders/
        │   └─ core/                         # loader_result_t等
        ├─ materials/
        ├─ pipelines/
        ├─ registries/
        ├─ shaders/
        └─ textures/
            └─ core/                         # texture_result_t、texture metadata
```

### Context — `engine/resource`と`renderer/resources`の比較から始まった

#### 1. 当初の問題はCPU / GPUによるResource配置の二分だった

従来のGLCEには、主にCPU側のGeometry、Loader、Texture CPU Resource等を置く`engine/resource/`と、Shader、GPU Texture、VBO Manager等を置くRenderer内部のResource領域が並存していた。ところがImport TransactionはCPUでのLoad / CreateからGPU Upload、Registry Registrationまでを横断し、ResourceのIdentity、Ownership、LifecycleもCPU / GPUの区分では完結しない。

MeshとModelを新設するに当たり、このままでは「どちらのResource領域がそれらを所有するのか」を明快に説明できない。そこで単なるパスの短縮ではなく、**Resourceが何に使用され、そのLifetimeとOwnershipを誰が統括するか**を基準に配置を検討した。

#### 2. 第一の候補は`engine/resource`を共通Resource領域として拡張する案だった

Geometryを将来のCollision / Physics等でも使う可能性を考慮すれば、CPUデータをRendererから独立させ、Renderer側のShader / Registry / Pipelineまで含めて`engine/resource`へ集約する案には合理性がある。一般用途のAsset / Resource Domainを先に作る構想も検討できる。

しかし現行のShaderやGPU Texture、VBO ManagerにはRenderer Backendへの強い依存があり、現行Resource Pipeline / RegistryもRenderer描画を成立させるための構成要素である。これらをEngine直下へ移してもRenderer依存が消えるわけではなく、**一般Resourceと名乗る層にRenderer固有の意味と依存を移すだけ**になりかねない。将来の再利用を根拠に、現在存在しない共有Authorityを先行して構築することは採用しなかった。

#### 3. 第二の候補はRendererの`resources`へ集約する案だった

現在のResource群の主要ConsumerはRendererである。Renderer用途のGeometry、Texture、Material、Shader、Registry、Pipelineを`renderer/resources/`にまとめれば、CPU/GPUの物理的な置き場所ではなく、**Renderer Resourceとしての目的・Lifecycle・Ownership**で境界を説明できる。

Renderer外で必要な共通機能まで移すわけではない。例えば`geometry_primitive`は依然Engine基盤に残す。将来、物理・衝突判定向けの独立したGeometry Authorityや共通Asset Domainの必要性が具体化したときは、その要件に基づいて再分割を検討できる。この条件付きの設計を採用した。

#### 4. Range AllocatorはResource用途ではなくMechanismで判断した

Range AllocatorはVBO用に使われていても、GPU Memory Objectそのもののallocation / destructionを所有しない。実GPU Buffer操作やRangeとGPU Bufferの結合はVBO Manager／Backendの責務であり、Range Allocator自身が提供するのは論理的なbyte offset rangeのallocation / freeである。そのため、Renderer内部に残すより`engine/memory`へ移す方が機構の責務を正確に表す。

#### 5. 当初はDirectory移動と機能変更を分離する予定だった

当初のR0はDirectory Consolidationを先に独立して完了し、API SemanticsやOwnership再編を後続Workへ分離する計画だった。この判断は、差分が大きくなったときの回帰要因を特定しやすくするためのものだった。

しかしDirectory再編に伴い、旧`engine/resource/core`に集約されていた`resource_result_t`とError Conversionをどこへ移すべきかが実問題となった。共通Coreを機械的に移設するだけでは、Geometry・Loader・Textureそれぞれの責務とError Vocabularyの不一致を固定化してしまう。そこで今回の実装では、**Directoryの移動に加えてResult Domainの切り分けを行う**方針へ拡張した。

この追加変更は、Renderer Frontend / Mesh / Model実装まで同時に始めたことを意味しない。既存Ownershipと描画経路は保ち、Result型とそのConversion Boundaryだけを整合させた。

### Result Domainの整理

| Domain | Result型 | 主な責務 |
|---|---|---|
| Geometry | `geometry_result_t` | CPU Geometry生成・変換・管理等のGeometry操作 |
| Loader | `loader_result_t` | 外部File / Formatの読み込み、Parsing、受理可否 |
| Texture | `texture_result_t` | CPU / GPU Texture Resourceの操作 |
| Resource Pipeline | `resource_pipeline_result_t` | Import Transaction / Orchestration |
| Resource Registry | `resource_registry_result_t` | Identity / Registration / Release / Ownership |
| Render Resource | `render_resource_result_t` | 現行Render Resource API / Ownership Root |

Geometry Domainに一般的なFile Read Errorを背負わせる必要はなく、Loaderには`UNSUPPORTED_FILE`、File Open / Read関連のFailureが必要である。TextureにはTexture Resourceとしての操作結果がある。元の共通Result型を場所だけ変えて維持するよりも、**Result Semanticsを責務境界に局所化する**方が説明可能である。

各Domainが必要な下位ResultのConversionを所有し、上位Pipeline / Render Resourceは自身のResult Domainへ明示的に変換する。Resource名を含む独立既存Domain（`RESOURCE_PIPELINE_*`、`RESOURCE_REGISTRY_*`、`RENDER_RESOURCE_*`）を、旧`RESOURCE_*`と混同しない。

### Renderer共有Texture設定型のSemantic Ownershipと依存方向

旧Resource Coreの廃止に際して、Textureに関係する型をすべて`resources/textures/core`へ移せばよいわけではないことも確認した。具体的には次の3型と各Validatorである。

- `texture_min_filter_config_t` / `texture_min_filter_config_is_valid()`
- `texture_mag_filter_config_t` / `texture_mag_filter_config_is_valid()`
- `texture_wrap_config_t` / `texture_wrap_config_is_valid()`

これらはPixel DataのWidth、Height、Channel Count等のTexture Resource Metadataを定義する型ではない。TextureをRendererでどのようにSampling / Filtering / Wrappingするかに関する設定値であり、現行の`renderer_backend_texture_create()`と`texture_gpu_resource_create()`の双方が使用する**Renderer内部の共有契約**である。

もしこれらを`resources/textures/core`に配置すると、Renderer BackendがResource配下の設定型に依存する。一方でTexture GPU ResourceはRenderer Backendを利用するため、Backend → Texture Resource側の型参照と、Texture Resource → Backendの利用が併存し、依存方向が双方向になりやすい。実際の循環Includeの発生を待つのではなく、**共通の契約を一方のConsumerに所有させない**構造を採用した。

そこでFilter / Wrapの型とValidatorは`engine/systems/renderer/core/renderer_types.h`および対応する`.c`をOwnerとし、Renderer BackendとTexture GPU Resourceの双方が同じ上位の共有契約を参照する。依存方向は次のように整理できる。

```text
renderer/core/renderer_types.h
     ↑                      ↑
renderer_backend/     resources/textures/
     ↑                      │
     └──────────────────────┘   (Texture GPU ResourceがBackendを利用)
```

これに対して`texture_resource_info_t`はGLCE内部のTexture Resource自体のMetadataであり、Texture DomainがField間RelationとValidatorを所有する。**同じ「Texture関連の型」であっても、共有Renderer設定とResource固有MetadataではSemantic Ownerが異なる**という判断である。

### Considered / Rejected Alternatives

- **共通`resource_result_t`を`renderer/resources/core`へそのまま移す。** Directory移動は容易だが、異なる責務のError Semanticsが共通型へ残るため採用しない。
- **Filter / Wrap設定型を`resources/textures/core`へ集約する。** Texture関連という名称上のまとまりは得られるが、Renderer BackendがResource Domainの型へ依存することになり、Texture ResourceからBackendへの依存と合わせて双方向依存を生みやすいため採用しない。
- **全Resource SubdomainのResult Conversionを共通Coreへ集中させる。** 一見重複を避けられるが、各Domainの依存・Failure Semanticsを把握しにくくし、共通CoreがすべてのSubdomainの依存を集めるため採用しない。
- **`engine/resource`へRenderer Resource全体を集約する。** 将来の一般Asset利用には余地がある一方、現状のRenderer依存をEngine共通Resourceとして見せることになるため今回は採用しない。
- **CPU側とGPU側を従来どおり分離する。** Pipeline / RegistryのTransaction・Ownershipが分割境界を横断し続けるため採用しない。
- **Renderer外のScene / Physics / Collisionを先行実装する。** 具体的ConsumerやCoordinate Authorityが未確定であり、現行R0の前提条件にしない。
- **今回Frontend / Mesh / Modelまでまとめて実装する。** Ownership移管・Draw Route変更とDirectory / Result変更を同時に行うと検証範囲が過大になるため、R1以降へ分離する。

### Consequences

- `renderer/resources/`はRenderer向けの各Resource Subdomainを束ねるが、それ自体が巨大な共通Resource型や万能Resultを提供することを要求しない。
- `renderer/core`はBackendとResourceが共有するRenderer設定契約を保持し、`resources/textures/core`はTexture Resource固有のMetadata / Result / Validatorを保持する。所属は名称やGPU/CPU分類ではなく、どのConsumerに対してどのContractを提供するかで決める。
- Geometry / Loader / Texture間の直接依存、LoaderとResource Metadataの境界は、実際のSemantic Ownershipに基づいて個別に判断する。必要な依存まで排除するために抽象型を機械的に追加しない。
- Existing `render_resources`、Registry／PipelineのTransaction / Ownership Contract、Texture Lifetime、Shader・Backend Borrowは、Frontend移行まで現行のままとする。
- 本DecisionのImplementation完了は、R1以降のMesh / Model / Frontend / Render Packet / Frame Allocatorが実装済みであることを意味しない。
- 実装変更と文書の更新は区別する。Source内の旧`Resource Core`へのコメント参照などは、別途Source Documentation整合として検証する。

### Revisit Conditions

- Renderer以外の独立したAsset OwnerやGeometry / Texture Consumerが生まれ、共通Resource Domainに実利が生じた場合。
- Physics / Collision / SimulationのAuthority・LifetimeがRendererと異なることが具体化した場合。
- Geometry / Loader / TextureのResult型の重複が、共通Result Contractを導入するに足る実問題となった場合。ただし単純な列挙子の重複だけでは理由としない。
- Renderer ResourceのAPI／Lifetimeが変化し、現行のSubdomain配置が責務を説明しなくなった場合。

### Related Decisions / Documents

- 2026-10-15「Renderer専用ResourceをRenderer Domainへ統合し、Range AllocatorをMemory Domainへ移動する」— **既存の配置判断を履歴として維持し、本Decisionが実装結果と追加変更を記録する**。
- 2026-10-15「Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする」— Target Architectureは引き続きImplementation Pending。
- `design_notes.md` — Renderer Resource Domain and Frontend Migration
- `glce_near_term_todo.md` — R1以降のRenderer / Model track

---

## Decision: Texture Resource MetadataのSemantic OwnerをTexture Domainとし、Loaderからの直接利用を当面維持する

**Status:** Partially Superseded（旧Metadata表現を更新。BMP LoaderのExternal Trust BoundaryとCPU LayoutのSemantic Ownerは維持）  
**Update (2026-11-26):** `texture_resource_info_t`とそのValidatorは廃止し、CPU側のPixel Layoutを`texture_cpu_pixel_layout_t`で表す。BMP Loaderはこの型を直接利用し、GPU Formatを決定しない。GPU Texture設定はRenderer Backend側が所有し、CPU表現からGPU表現への対応付けはPipeline等が担当する。以下の旧Metadata型に関する記述は当時の履歴とする。2026-11-26「TextureのCPU側Pixel RepresentationとGPU側Storage Formatを分離する」を参照する。  
**Date:** 2026-10-15  
**Scope:** Texture Metadata / Loader / External Trust Boundary / Dependency / Validation Ownership

### Decision

- `texture_resource_info_t`を`engine/systems/renderer/resources/textures/core/texture_types.h`に配置する。`texture_resource_info_is_valid()`もTexture Domainが所有する。
- Width、Height、Channel Count、Pixel Data Size等のMetadata FieldおよびField間RelationのSemantic OwnershipをTexture Domainに置く。
- `bmp_loader`はExternal BMP representationを読み込み、BMP固有のHeader / File Range / Pixel Formatを検証し、必要なNormalizationを実行して、GLCE内部で利用するPixel Dataと`texture_resource_info_t`を生成する。
- BMP LoaderはTexture Metadata Semanticを独自に再定義せず、受理するCandidateのFinal ValidationでTexture Domainの`texture_resource_info_is_valid()`を利用する。
- Texture CPU Resourceは有効なMetadataとOwned Pixel StorageとのRelation、Ownership / Lifetimeを管理し、Metadata固有のSemantic Validationを重複実装しない。
- **LoaderがTexture DomainのMetadata型およびValidatorに直接依存する構造を、当面意図的に許容する。** その依存を解消するためだけにBMP Loader固有のDecoded Typeや追加変換APIを先行導入しない。
- Loaderは引き続きExternal Trust Boundaryである。File由来のMalformed / Unsupported RepresentationをInternal `DATA_CORRUPTED`と機械的に混同しない。Result Conversion時も故障のProvenanceを勝手に再分類しない。
- 現行`bmp_loader`および`stl_ascii_loader`等は、汎用File DecoderではなくRenderer Resource用のLoaderとして`renderer/resources/loaders/`に置く。External FormatのParse / Decodeに加えて、現行のGLCE内部Resource表現へのNormalizationやCandidate生成を担うためである。
- GLCEが実装・保守するResource Loaderと、外部から取り込むThird-party Decoderを区別する。`vendors/`等のThird-party Code管理領域を、GLCE固有Loaderの配置先としては採用しない。汎用Decoder層の抽出と配置は具体的な再利用需要が発生した段階で判断する。

### Context — 旧Resource Coreの解体時に現れた依存の問題

従来、`texture_resource_info_t`とそのValidatorは旧`engine/resource/core`に位置していた。そのためBMP LoaderとTexture CPU Resourceは、共通Coreを介して同じMetadata Semanticsを参照できた。しかし旧Resource Coreを廃止すると、Metadataの正式なOwnerを決める必要がある。

Metadataの各Fieldを定義するのはBMP Formatそのものではない。BMPはExternal Source Formatの一つであり、GLCE内部のTexture Resourceが保持するNormalized Metadataを規定する主体はTexture Domainである。Loader専用の型として閉じ込めると、他のTexture生成経路（Solid Color等）から同じMetadata Semanticsを共有しにくくなる。

一方で、この型をTexture Domainへ移すとBMP LoaderからTexture Domainへの直接Include Dependencyが発生する。この依存を不自然と見なし、`bmp_decoded_image_t`等の中間型とLoader→Pipeline→Texture変換を必須にする案も考えられる。しかし、現状ではBMP LoaderはGLCE内部で使用できるTexture Pixel Representationへの変換まで担っており、追加型を設けてもField Copyと二重Validationが増えるだけになる可能性がある。

そのため、**現状の具体的なConsumerと責務に合う簡潔な直接依存を採用し、抽象化のためだけの抽象化を避けた**。

### Resource Loaderと汎用Decoderを区別した理由

「BMPやSTLのFileを読み取る」という機能だけを取り出せば、必ずしもRenderer固有ではない。この観点から、Loaderを`engine`直下の汎用入出力機能へ置く案や、Third-party Decoderと同じ領域に置く案も検討した。

ただし、現行のGLCE Loaderが実際に提供する契約は、単なるByte列のDecodeにとどまらない。BMP LoaderはExternal BMPを読み込み、必要なPixel Normalizationを行い、Texture Domainが定義する`texture_resource_info_t`を組み立てる。STL ASCII Loaderも、External Geometry FormatからGLCE内部のVertex Representationを構築し、受理に必要なValidationを行う。いずれも**Renderer Resourceを構成するためのExternal Trust Boundary**として振る舞っている。

責務の区別は次のとおりである。

| 区分 | 主な責務 | 現時点の判断 |
|---|---|---|
| 汎用Decoder / Parser | 外部Formatから一般的なDecoded Representationを得る。Renderer固有ResourceへのAdmissionは前提としない | 将来の独立利用が具体化するまで独立層を設けない |
| GLCE Renderer Resource Loader | 外部Formatを受理し、現行Renderer Resourceに適したNormalized Data / Candidateを生成する | `renderer/resources/loaders/`に配置する |
| Resource Pipeline | Load、CPU/GPU Resourceの構築、Registry Registration等のTransactionをOrchestrateする | `renderer/resources/pipelines/`に配置し、Loaderと役割を分ける |
| Third-party Decoder | 外部Projectから導入した実装そのもの | `vendors/`等のThird-party管理領域の対象候補。GLCE固有Loaderとは所有・保守の性質が異なる |

仮に`stb_image`や`tiny_obj_loader`等を採用しても、外部ライブラリ本体と、それを呼び出してGLCEのResource Contractへ接続するLoader / Adapterは別の責務である。`vendors/`という名称はThird-party Codeの管理先を例示するものであり、本Decisionが既存の`vendors/` Directoryや特定ライブラリの採用を宣言するものではない。

このため、**一般化の可能性だけで現行LoaderをRenderer外へ移したり、追加のDecoded Intermediate Typeを必須にしたりしない**。Renderer外でのDecode再利用、複数Format間の共有Normalization、Offline Asset Pipeline等の具体的な要件が成立したときに切り出しを再検討する。

### Rationale

- Semantic OwnerがTexture Domainであると明確にでき、BMP LoaderとTexture CPU ResourceでMetadata Conditionの別定義を作らずに済む。
- BMP LoaderはExternal Trust BoundaryのFormat受理、Decode / Normalize、Resource Metadata Candidate生成に集中できる。
- Texture CPU ResourceはOwned StorageのLifecycleと、成立済みMetadata Contractの保持を中心に設計できる。
- Texture MetadataのContractをSourceごとに複製せず、将来の別Format LoaderやProcedural Texture生成でも同じValidatorを利用できる。
- 追加の中間Representation、Conversion、Allocation / Copy、Validatorを現段階で増やさずに済む。

### Considered / Rejected Alternatives

- **MetadataのSemantic OwnerをLoaderへ移す。** GLCE内部ResourceのSemanticがExternal BMP Formatに従属し、別SourceのTextureで再利用しにくいため採用しない。
- **旧`resources/core`を残し、共通Resource型としてMetadataを保管する。** 実際にはTexture固有のSemanticsであり、旧Coreを形式上温存することになるため採用しない。
- **Loader専用のDecoded Image型を導入し、Pipeline側でTexture Metadataへ変換する。** 将来の再利用には有効だが、現状の単一利用では変換とValidationが重複するため先行導入しない。
- **LoaderとTexture CPU Resource双方でMetadataのField間Relationを検証する。** Semantic Ownerを複数化し、変更時の整合性維持を難しくするため採用しない。
- **Loaderの全責務をExternal Byte Parserだけに限定する。** 現行ではGLCE内部形式へのNormalizationを含むExternal Trust Boundaryとして自然に機能しており、全面再設計の実需がないため採用しない。
- **GLCE固有のLoaderを一律にEngine直下の汎用Decoder領域へ移す。** 既存LoaderはRenderer Resource Representationを直接構築しているため、汎用と称しても現在のSemantic Dependencyは消えない。独立した利用要件が生じるまで採用しない。
- **GLCE固有Loaderを`vendors/`等のThird-party Code管理領域へ置く。** External Libraryの原典実装と、GLCEが所有するResource Loaderの責務・保守境界を混同するため採用しない。

### Consequences

- `bmp_loader`はTexture Domainの型／Validatorを利用する。一方でTexture DomainはBMP File Format／Loader固有のDetailsを知る必要がない。
- GLCE固有のLoaderは現状Renderer Resource Domainに属するが、今後汎用Decoderを利用する実装へ変更しても、Third-party CodeそのものとResource Admission／NormalizationのGLCE側契約を混同しない。
- `stl_ascii_loader`等、Texture以外のLoaderも一律のDecoded Intermediate Typeへ強制移行しない。それぞれのExternal Formatと利用先に応じた責務を保つ。
- `loader_result_t`と`texture_result_t`は独立し、BMP LoaderのResultとTexture ResourceのResultの変換は必要な上位Boundaryで明示的に行う。
- Texture MetadataのValidityはTexture Domainが定義するが、File由来のCandidateをPublic Outputとして受理するTrust PromotionはLoaderの責務である。両者を混同しない。
- Dependencyの整理だけを理由に別途「Loader Architecture Refactoring」を今すぐ実装キューへ入れない。再検討条件が成立した際に独立Work化する。

### Revisit Conditions

- BMP DecoderをRenderer外の用途でも再利用する必要が現れた場合。
- 複数のLoader / Procedural Source間で、共通Decoded Image Representationや共通Conversionを設ける具体的利益が判明した場合。
- LoaderからTexture Domainへの依存により、現実にBuild・Test・Portability等の不利益が発生した場合。
- Decode／NormalizeとTexture Resource Admissionの責務を分離する必要が、Streaming／Offline Conversion／Asset Pipeline等の実装で具体化した場合。

### Related Decisions / Documents

- 2026-10-15「Renderer Resource Directory Consolidationの実装完了とResource Core廃止に伴うResult Domain再編」
- 旧Decision「Texture resource validation responsibilityをBMP Loader / Resource Core / Texture CPU Resourceへ分離する」— **責務の基本思想は維持し、MetadataのSemantic Ownerの所属のみ今回の判断へ更新した**。旧本文は当時の履歴として保持する。
- `glce_near_term_todo.md` — 次WorkではLoader全体の再設計を前提条件にしない
- `design_notes.md` — Texture Resource Lifecycle and Registration


---

## Decision: Mesh / Coordinate / Modelの責務を分離し、Model所有のPointer-based Coordinate Treeを採用する

**Status:** Partially Superseded（Mesh / Coordinate / Treeの責務分離を維持。Engine内へのModel配置は2026-10-27 Decisionで更新）  
**Update (2026-10-27):** MeshとCoordinateの責務分離および当面のPointer-based Treeは維持するが、Modelを`renderer/resources/`の正式なOwner Domainとする配置判断は2026-10-27 Decisionで置換する。
**Date:** 2026-10-16  
**Scope:** Renderer / Mesh / Model / Coordinate / Resource Reference / Tree Structure / Identity

### Decision

- Rendering Vertical Slice / Shader種別ごとの`line_mesh_t`、`point_mesh_t`、`ui_mesh_t`、`untextured_mesh_t`は、独立した非opaque Value Typeとする。当面はGeometry / Material / Texture等のRegistry Resourceの**IDによる非所有参照**を組み合わせる。`line_mesh_t`は描画色も保持する。Mesh自身はResourceの実体や登録IdentityのAuthority、Model Matrix / Coordinateを持たない。
- Mesh Value Typeは、現時点で独立したConstructor / Destructor / Getter / Setterを必要としない。型自身に検証すべき追加Semantic Invariantがなければ、`xxx_mesh_is_valid()`も機械的に設けない。Resource IDに対応する登録済みResourceの有無は、Registryを利用する側のOperation Contractで確認する。
- Mesh種別の独立性を保ち、`meshes/`配下に各`xxx_mesh.h`を配置する方向とする。対応する`.c`は処理を必要とするときだけ追加し、`meshes/core/`は共有される独立した責務が生まれるまで設けない。
- Modelは異なるMesh種別を混在させて構成し、**Model内のMeshの識別名`mesh_name`、Mesh参照群、およびCoordinateとのBindingを管理**する。Mesh Nameを`xxx_mesh_t`へ組み込まない。
- CoordinateはLocal Transformおよび親子関係を持つ空間的な基準点とし、**Meshを持たないCoordinateを有効とする**。一つのCoordinateへ複数Meshを関連付けられる。Coordinate NameはModel内での識別と外部からの参照に用いる。
- **ModelがCoordinate TreeのStorage / Lifetime Ownerとなる。TreeはPointer-basedとし、World Transformの階層合成にはDepth-First Traversalを使用する。** 兄弟関係は共通のParentから導出し、独立したSibling指定をConfigurationの前提条件にはしない。
- 当面はModel構築時にCoordinate Treeの親子構造を確定し、構築後はLocal Transformのみ変更可能とする。構築後のReparentingは未実装の将来機能とする。
- Coordinate Treeを持つ領域は、独立した汎用Spatial Systemを先行導入せず、当面`engine/systems/renderer/resources/model/`とする。`model/coordinate`と`model/model`のModuleを設け、複数種別のMeshを扱うModelを単一の責務領域としてまとめる。
- Camera / Light等は将来、Geometryを持たないCoordinateのWorld Transformを参照して配置を追従できる。CoordinateにCamera / Light ResourceのOwnershipを与えることは、このDecisionには含めない。

### Context

2026-10-15「MeshはShader別Value Typeとし、当面ModelがCoordinateを所有する」では、ModelがCoordinate配列を保持する候補とし、ID参照／Borrowed Pointer参照、MeshとCoordinateの関係、内部表現を未確定としていた。

その後、PenguinのBody / Head / Wingの階層操作に加え、Geometryを持たないCamera Anchor、Light Anchor、同一Coordinateへの複数Mesh関連付け、Model内部のMesh識別を必要とすることが明らかになった。また、Coordinate構造の可読性を優先し、配列で階層関係を表す案からPointer-based Treeへ方針を変更した。

Meshは描画Resourceの組合せ、Coordinateは空間的基準、Modelは両者の構成と関連付けという責務に分けることで、MeshのResource参照と空間的配置を一対一に固定しない設計とした。

### Rationale

- Pointerで親子関係を表現すると、Model内の階層構造とDepth-First Traversalを実装・観察しやすい。現段階では未計測のAllocation Costより構造の分かりやすさを重視する。
- Pointer-based TreeでもNodeごとの個別Allocationは必須ではない。将来Memory Layout / Allocation Strategyを変更する余地がある。
- 空Coordinateを許すことで、描画されない基準点もWorld Transformを持てる。Camera / Spot Lightの取り付けやロボット機構の基準点に利用できる。
- 同じCoordinateに複数Meshを結び付けられ、MeshのResource CompositionとModel内の配置を独立して変更できる。
- Mesh Name / Coordinate NameのAuthorityをModelへ集め、Geometry / Material / TextureのRegistration Identityを既存Registryへ残せる。
- 特定のMesh種別に共通のLifecycle / Validator / Configを強制せず、Vertical Sliceごとの実需に応じた機能追加ができる。
- 将来のSpatial System移管を想定した汎用Subsystemを、現在のModel構築の前提条件にしない。

### Considered / Deferred Alternatives

- **Array-based Coordinate Treeを最初から採用する。** Data LocalityやAllocation回数の面で利点があり得るが、現段階ではPointer-basedの構造的な明快さを採る。性能・Allocationが実問題となったら再検討する。
- **MeshとCoordinateを一対一に対応させる。** 空Coordinateや一つのCoordinateに複数Meshを結び付ける要求を表現できない。
- **Mesh自身にTransform / Mesh Nameを含める。** Resource CompositionとModel内のPlacement / Identityを混在させるため採用しない。
- **Model構築後のReparentingを今回実装する。** 現在のPenguin検証には不要であり、Transform維持方式、Cycle Prevention、Ownership / Lifetimeの契約が増えるため保留する。
- **`renderer/resources/coordinates/`をModelと同列のDomainとして設ける。** 現在のCoordinate TreeはModel-ownedであり、独立したSpatial Authorityを先行して仮定しないため、当面は`model/`に所属させる。
- **全Meshへ共通のMesh Registryや共通Configを必須化する。** Mesh Identityは当面Modelが管理し、既存Resource Registryとは異なる新たなOwnerの必要性が確認されていない。

### Consequences

- 2026-10-15の旧Decisionにある「Coordinate配列」および「Resource参照方式未決定」は、**当面のTarget Architectureについて本Decisionが更新する**。旧Decision本文は当時の検討履歴として保持する。
- Pointer-based Treeについて、Root / Parent / Child / Siblingの具体的なPointer表現、Node Storage、Construction / Destruction、World Transform Cache、TreeのCanonical Invariantは実装時に決定する。
- Meshの`uint16_t` Resource IDが未登録・解放済み・再利用済みかどうかは、Mesh Value自体の型だけでは判定できない。参照している間のResource Lifetime / Release Orderは、当該構築・描画経路のContractとして整理する。
- `line_mesh` / `point_mesh`は主にApplication由来の動的描画要求に用いるため、専用Mesh Configを当面設けない。`ui_mesh` / `untextured_mesh`のConfig型とValidatorはAsset利用経路の需要に応じて後から確定する。
- Tree構造の固定は今回の実装段階に限る。ロボットのリンク再接続等の具体的要求が生じれば、Runtime Reparentingを独立Workとして設計する。

### Revisit Conditions

- Coordinate NodeごとのAllocation、Traversal、Cache Localityが実際の性能・Memory制約となった場合。
- Runtimeで部位を取り外し、別の親へ接続するRobot / Assembly等のReparenting要求が具体化した場合。
- Physics / Collision / Scene等がRendererのModelから独立したCoordinate Authorityを必要とした場合。
- 複数Model間のMesh共有により、Modelを越えたMesh Identity / Lifetime管理が必要になった場合。

### Related Decisions / Documents

- 2026-10-15「MeshはShader別Value Typeとし、当面ModelがCoordinateを所有する」— CoordinateのRepresentationおよび当面のID参照方式を本Decisionで更新する。
- 2026-10-15「Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする」
- `design_notes.md` — Mesh / Model / Coordinate / Render Packet Architecture
- `glce_near_term_todo.md` — R1 / R2、Coordinate ReparentingのDeferred項目

---

## Decision: Render PacketをShader別Draw Collectionとし、Model連携を先に検証してからOrchestrationを抽出する

**Status:** Accepted / Partially Implemented（Sample RobotのPacket描画経路は成立、他Sceneへの展開と共通化は未確定）  
**Update (2026-11-13):** Render Packetは現在Engine側Moduleとして実装され、Sample Robot Sceneでは自身がPacketを所有し、`draw()`内でDraw Requestを構築してRenderer Frontendへ渡す経路が成立した。Shader / Mesh種別ごとのCollectionと、Mesh + Matrixを用いるRenderer Boundaryという基本方針を維持する。2026-10-27時点の「未実装・将来候補」は当時の履歴である。ただしSTL Viewerへの展開、Scene間共通化、Packetの容量管理・Frame Storage・Render Pass等は今回確定しない。

**Update (2026-10-27):** Render Packetの将来のCollection案は維持する。一方、2026-10-27の静止Robot描画はFrontendのMesh + Matrix Drawで成立したため、PacketがModel描画の前提条件であるかのようには扱わない。
**Date:** 2026-10-16  
**Scope:** Renderer / Render Packet / Model Integration / Application Prototyping / Configuration / Module Extraction

### Decision

- Render Packetは**Shader / Mesh種別ごとのCollection**を基本構造とし、CollectionごとにCountと連続したDraw要素群を持つ方向とする。Renderer側はShaderを有効化してから、そのShaderに対応するDraw要素を順に処理する。
- Coordinate TreeのDepth-First TraversalによるWorld Transform導出と、Shader別のDraw順序は別責務とする。Render Packetは描画実行に必要なMesh Resource参照とModel / World Transformの対応を持てるようにするが、最終的なDraw EntryのRepresentation、Borrow / Copy、Transformの保持方法はR4で決める。
- 当面は半透明UI等のDraw Order要求のためにRender Pass一般化や複雑なSorting Mechanismを先行導入しない。必要になった時点でRender Packet周辺の描画順序・Pass設計を再検討する。
- Mesh / Coordinate / ModelのData Modelと連携を先に成立させ、**Application内で既存Geometry / Material / Texture Pipeline・Registryを使用してハードコーディングで構築・描画を検証**する。実際の責務・Contractを確認してから、必要な処理を適切なEngine Moduleへ抽出する。
- 新規`xxx_mesh_pipeline`とMesh Registryは当面設けない。ModelがMesh IdentityとBindingを扱い、Geometry / Material / Textureの実体・Registration Identityは既存Registryが管理する。新規Orchestration / Mesh Registryが必要かどうかは実際の処理から再評価する。既存Resource Pipelineを廃止する判断ではない。
- Mesh単体のConfiguration Fileは設けない。将来の**Model Configuration File**にMesh Resource参照、Mesh Name、Coordinate階層・Binding、Transform、Asset Path等を記述する構想とするが、Format / Loader / Config Value Typeの具体仕様はRuntime Modelの構築・描画検証後に決定する。
- 完成したRenderer / Model構造をもとに、`README.md`でModel / Mesh / Geometry / Material / Coordinateの概念・連携と、Vertical Slice、Model→Render Packet→Drawの関係を説明する独立したDocumentation Workを行う。READMEは実装済みのContractを説明し、未実装のTargetを実装済みとして扱わない。

### Context

当初はModel Configuration Fileの各`[mesh]`から`xxx_mesh_config_t`を生成し、専用Mesh Pipelineへ渡して下位Geometry / MaterialのPipelineを呼び出す構成を想定した。またMesh単位のConfiguration Fileは作らない方針を選んだ。

しかし、Line / Point Meshは外部FileのImportよりApplicationの動的要求から描画することが主用途である。さらに、Geometry / Material等のImport PipelineとRegistryは既に存在するため、Mesh Pipeline / Mesh Registryを先に設けると新しい責務を実装経験なしに固定することになる。

このため、まずPointer-based Coordinate Tree、空Coordinate、複数Mesh Binding、Penguinの部位操作を実際に動かし、ModelからDraw要求を得る経路を検証する順序へ変更した。

### Rationale

- Configuration FormatへRuntime Data Modelを従属させず、先に内部Contractと動作を確定できる。
- Applicationで構築手順を観察し、実際に必要なImport、Rollback、Resource再利用、Bindingの責務を発見できる。
- 既存のStateless Resource Pipeline / RegistryのOwnership Commitと、未確定のModel構築Orchestrationを混同しない。
- Shader別Collectionにより、Shader BindとDraw Loopをまとめられる。Treeの論理的な並びにGPU描画順を拘束されない。
- Modelの空間的StructureとFrame単位の描画最適化Representationを別々に設計できる。
- GLCEの中心概念が実際に成立してからREADMEへ明文化することで、理念を先行させず具体例でArchitectureを説明できる。

### Considered / Deferred Alternatives

- **初めから`xxx_mesh_pipeline`とMesh Registryを導入する。** Geometry / Material等の既存Resource管理との責務重複を確認できていないため保留する。
- **初めからModel Configuration File / Loader / Mesh Config Validatorを実装する。** Tree / Binding / Transform / Importの契約が未成熟な状態で外部Formatを固定するため後回しにする。
- **Model内のTree Traversal順をそのまま最終描画順とする。** Shader切替の集約とDraw Orderの独立性を損なうため採用しない。
- **全Render Pass / Alpha Sorting機構を先行実装する。** 現段階の描画検証に不要であり、半透明UI等の実需要発生時にPacket周辺から再検討する。

### Consequences

- 既存R1〜R5の段階的なIntegration計画を維持しつつ、R1 / R2ではModel構築・描画のApplication-side試行を優先する。R3では既存`render_resources`をFrontend OwnershipとStateless Mesh Rendererへ移管し、R4でShader別Render Packet / Frame Allocatorを接続する。
- Model構築時のResource Import順、既存Resource再利用の判断、途中Failure時のRollbackは、実装時にTransaction Boundaryを確認して設計する。
- Shader別Render Packetに必要なWorld Transformの転送形態、Mesh ValueのCopy / Borrow、Count / Capacity / Frame Lifetime、Alpha / UI Draw Orderは未確定のままとする。
- Asset RootのLocation Policyは既存どおりApplicationが所有し、Loader / Pipelineへ完成済みPathを渡す。Model Configuration File内のPath指定規則は後続Workで決める。
- READMEの中心概念・Vertical Slice / Rendering Flow説明は、R4〜R5の検証後に独立して着手する。Model Configuration Fileの完成はREADME着手条件にしない。

### Revisit Conditions

- Mesh Importが独立したTransactionを形成し、Application内での処理重複・Rollback Complexityが顕在化した場合。
- 複数Model間でMesh Value自身の独立登録・共有・Lifetime管理が必要になった場合。
- 半透明UI、Alpha Blending、Pass別描画、ShaderをまたぐStrict Ordering等が具体的に必要になった場合。
- Model / Packet間でDraw EntryのCopy Cost、Borrow Lifetime、Capacityが問題になった場合。

### Related Decisions / Documents

- 2026-09-12「Application↔Engineの当面の論理boundaryをapplication.h/.cとする」
- 2026-09-12「Resource Pipelineはstateless orchestrationとして維持する」
- 2026-10-15「Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする」
- 2026-10-16「Mesh / Coordinate / Modelの責務を分離し、Model所有のPointer-based Coordinate Treeを採用する」
- `design_notes.md` — Mesh / Model / Coordinate / Render Packet Architecture
- `glce_near_term_todo.md` — R1〜R5、README Work、Deferred項目


---

## Decision: すべてのMeshを非共有のRender Modelへ所属させ、Coordinateに描画姿勢のAuthorityを集約する

**Status:** Partially Superseded（非共有Model / Treeを使う姿勢方式を2026-10-27に再採用。ただし全MeshのModel所属義務・Mesh内Coordinate IDは撤回）  
**Update (2026-10-27):** 2026-10-27のMesh Import APIにより、Modelに属さない単独Meshも正規に扱える。Mesh ValueへCoordinate IDを含める旧方式も撤回し、Model側のIndex対応配列を用いる。個別Model / Treeによる姿勢管理の有効性は本日の描画確認で再評価した。
**Date:** 2026-10-17  
**Scope:** Renderer / Render Model / Mesh / Coordinate / Ownership / Instance / Visibility / Resource Reference

### Decision

- **すべての`xxx_mesh_t`は必ず一つの`render_model_t`に所属する。** Modelを経由しない独立Mesh描画を、Applicationから見た別の通常経路として設けない。`line_mesh_t`や`point_mesh_t`も例外としない。一時的なLine / Point描画が必要なら、Applicationが当該用途のRender Modelを構築・利用できる。
- `render_model_t`は、**Model Transform Treeと0個以上のShader別Meshを持つ、独立した描画用Runtime Object**とする。Coordinateだけを持つMeshなしModelも有効であり、Coordinate TreeにはMeshを持たないNodeが存在してよい。Rootを持つTree自体の必須条件は実装済み`model_transform_tree`のContractに従う。
- Model自身と、Modelに所属するMesh Instanceは**異なるModel間で同じ可変Objectとして共有しない**。同一の構築定義からModelを複数作る場合も、それぞれのModelが独立したCoordinate Tree / Mesh構成と表示状態を保持する。Modelを複数の利用ModuleがLifetime内でBorrowすることは、この「共有しない」の禁止対象ではない。
- MeshはShader別の非opaque Value Typeとして、Geometry / Material / Texture等の**既存Registry Resource IDによる非所有参照**、およびModel内で所属する**Coordinate ID**を持つ。Mesh自体は頂点Data / Resource実体を所有しない。Line Meshの現行Color表現等、描画種別固有の情報は別途保持してよい。
- Meshは`translate` / `rotation` / Model Matrixなどの独立したTransformを**持たない**。Local Translation / RotationはCoordinate Treeが唯一のAuthorityとなる。描画時のWorld Matrixは、Meshが参照するCoordinateから取得する。個別の位置や回転が必要なら別のCoordinateを設けて所属させる。
- 一つのCoordinate IDを複数Meshから参照してよい。**Mesh側がCoordinate IDを直接保持する**ため、以前検討したModel内の別個のMesh–Coordinate Binding Collectionは、現時点では設けない。Coordinate側もMeshの存在・種類を認識しない。
- Modelは自身が所有するMesh群とCoordinate Treeの構造的整合性（例：Meshの参照先Coordinateが存在すること）およびLifecycleを管理する。ただしGeometry / Material / Texture Resourceの登録Identityと実体Ownershipは既存Registryに残し、Modelはそれを移動・複製・解放しない。
- **参照中ResourceのLifetime / Release OrderはApplication側の利用Contract**とする。複数Modelが同じGeometry / Material / Texture IDを参照してよいが、利用中のResourceを先にReleaseしないことはApplicationが保証する。参照カウント、Model間のReverse Reference Tracking、Generation付きHandleを、このためだけに先行導入しない。
- Modelに必要なRuntime操作として、Coordinate Transform変更と**Meshごとの汎用的な表示／非表示の変更**を認める方向とする。AABBなど特定用途を表す専用操作をRender Modelへ追加しない。Mesh識別方式、VisibilityをMesh Field / Model-managed Stateのどちらで表すか、構築後のその他Mutation範囲は具体的APIを設計する際に決める。
- Meshの構成・参照・所属CoordinateとCoordinate Treeの親子構造は、**当面、構築後に固定する方向**とする。Runtime Reparenting、Mesh追加・削除、Resource参照の差替えを今回の必須機能にしない。ただし変更を永続的に禁止するDecisionではない。

### Context

当初、Shader別MeshはGeometry / Material等をまとめる非opaqueなValue Typeとして検討され、Coordinate IDとLocal TransformはMeshから切り離してModelが別のBindingを持つ構造を想定していた。さらに同一Meshを複数Modelで共有する可能性も残していた。

しかし、同じGeometry ID / Material IDを使用する別のMeshを複数Modelへ配置する場合でも、重いVertex / GPU ResourceはRegistryで共有できる。ModelをまたいでMeshの可変状態まで共有すると、所属Coordinate、表示状態、Lifetime / Mutationの意味が複雑になる。

また、Line / PointだけにModel外の描画経路を認めると、ApplicationがMeshとModelのどちらを描画単位として使うべきか用途別に判断する必要が生じる。Penguinの部位、RobotのLink、LiDARのPoint Cloud、Camera / Light用の空Coordinate、診断用Line等を同じ概念で扱うことを重視し、全Meshの所属をRender Modelに統一した。

一度はMeshへCoordinate IDに加えてLocal Translation / Rotationを持たせる案も検討した。しかしLocal Transformは既存`model_transform_tree`が保持しているため、Mesh Local Transformを追加するとSpatial TransformのAuthorityが二つになる。Coordinate TreeにTransformを集約する判断とした。

### Rationale

- Applicationにとって描画要素の所属関係を一種類の概念（Render Model）に統一できる。Temporary Line / Pointだけ別のMesh APIや別の描画Architectureを設けずに済む。
- Geometry / Material等を共有したまま、ModelとMeshの可変状態は各描画Objectへ閉じられる。RobotやPenguinの個体ごとに異なる姿勢を表現できる。
- ModelごとにCoordinate Treeが独立しているため、Application固有の姿勢を各Modelへ適用する際の干渉を避けられる。
- MeshへCoordinate IDを持たせることで、別のBinding Collectionを重複管理せず、複数Meshが同じCoordinateを参照できる。
- 空Coordinateを許すことで、描画Resourceを持たないCamera / Light AnchorをSpatial Referenceとして利用できる。ModelがCamera / Light自体を所有する必要もない。
- TransformのAuthorityをCoordinate Treeへ集中でき、Mesh別TransformとTree Transformの重複を避けられる。
- ResourceのOwnership AuthorityをRegistryに維持し、ModelをResource Registration / Import / ReleaseのOwnerへ変えずに済む。
- 未計測のModel / Coordinate Allocation Costを理由として共有Definition / Instance機構やFrame専用描画経路を先行導入しない。まず実装・検証・計測する。

### Considered / Rejected or Deferred Alternatives

- **Modelをまたいで同一Mesh Instanceを共有する。** Meshが特定ModelのCoordinate / Visibilityを参照する以上、共有Mutable Stateの意味とOwnershipが複雑になる。Registry Resourceだけ共有する。
- **`render_model_t`をDefinitionとInstanceの二層に分離する。** 個体ごとのCoordinate Treeを持つ独立Modelと、共通Resource参照 / 再利用可能なConstruction Configで現在の要求を表現できる。大量Instancing等の計測可能な問題が生じたら再検討する。
- **Line / Pointの一時描画のみModel外で行う。** Applicationが描画対象種別に応じて別の概念を選ぶ必要があるため採用しない。一時Model生成・破棄のAllocation Costは実測する。
- **MeshにCoordinateから独立したTranslation / Rotationを持たせる。** Treeが既にTransformを持つためAuthorityが二重化する。必要なら子Coordinateを追加する。
- **Modelが別個のMesh–Coordinate Binding Collectionを所有する。** MeshがCoordinate IDを直接持てるため、現在の要件では重複Representationになる。
- **Model自身が参照中Resourceを管理・自動延命する。** Registry OwnershipとApplicationの参照Lifetime Contractで当面成立するため、Reference CountやReverse Lookup等を先行導入しない。
- **Runtime Reparenting / Meshの追加・削除を最初から必須にする。** 現時点の利用例は固定されたSpatial / Mesh構造と、Transform / Visibility変更で表現できるため保留する。

### Consequences

- `render_model_config_t`は、独立したModelを繰り返し構築可能な入力定義として設計する。各Mesh Configと所属Coordinateを対応付ける具体的Field、Coordinate Root表現、Resource Name / IDの解決Boundaryは**未確定**とする。
- `render_model_t`がModel Transform Treeを所有するためのConstructor / Destructor / Failure Rollbackを設計する。`model_transform_tree`のStorage / Validation責務とModelのLifecycle Ownerを区別する。
- MeshのID / Nameによる識別、各種別のStorage、Visibility Field / API、ModelのCanonical ValidationとGetter APIは実装段階で決定する。
- 既存Shader別Render Packetの方向性は維持し、将来PacketへMesh参照と所属CoordinateのWorld Matrixを渡せるようにする。Tree Traversal OrderとShader別Draw Orderは区別する。
- Line / Pointに関する既存のApplication→Render Resource直接描画経路は移行完了までの既存実装であり、今後のApplication-facingな通常描画Modelでは必ずRender Modelを用いる。
- GeometryのVerticesやColor等の内容更新はGeometry Resourceの責務であり、既存Meshが同じGeometry IDを参照したまま更新できることを目指す。Geometryの動的更新APIは別の設計課題とする。

### Revisit Conditions

- 同じModel定義を大量配置する際のCoordinate Tree / Mesh Metadataの重複が計測可能な問題となった場合。
- Temporary Model生成・破棄の頻度によってAllocation / Draw Performance上の問題が明確になった場合。
- Animation / Simulation / Asset Streaming等でMeshの動的追加・削除やResource参照差替えが必要となった場合。
- Geometry / Material等のHot ReloadやCross-owner Resource SharingによりApplication単独のLifetime Contractでは管理が困難になった場合。
- Renderer外のPhysics / Scene等がTransform Authorityを必要とし、Spatial Ownershipの境界を再検討する場合。

### Related Decisions / Documents

- 2026-10-15「MeshはShader別Value Typeとし、当面ModelがCoordinateを所有する」— **MeshにCoordinate IDを持たせずModel側Bindingを検討する旧方針を変更する**。Shader別Value Type / Registry非所有参照という基本部分は維持する。
- 2026-10-16「Mesh / Coordinate / Modelの責務を分離し、Model所有のPointer-based Coordinate Treeを採用する」— **独立Binding Collectionを必要としないようMesh–Coordinate関係の表現を更新する**。Pointer-based Tree / 空Coordinate等は維持する。
- 2026-10-16「Render PacketをShader別Draw Collectionとし、Model連携を先に検証してからOrchestrationを抽出する」
- `design_notes.md` — Mesh / Model / Coordinate / Render Packet Architecture
- `glce_near_term_todo.md` — Renderer / Model Integration Work

---

## Decision: Application固有Modelが姿勢と診断描画の意味を管理し、Render Modelを汎用描画構成に限定する

**Status:** Accepted（Robot固有SemanticをApplicationへ置く判断を維持。Render ModelのEngine内配置は2026-10-27 Decisionで変更）  
**Update (2026-10-27):** Application固有の関節・診断描画Semanticと汎用的なMesh–Coordinate対応の分離は維持する。Render ModelおよびModel Transform Treeの最終的な所属先については2026-10-27のEngine全体からModelを分離するTarget Architectureを優先する。
**Date:** 2026-10-17  
**Scope:** Application Model / Render Model / Robot Posture / AABB Visualization / Line / Point Geometry / Debug Rendering

### Decision

- `render_model_t`は、Penguin、Robot、LiDAR、Camera等のApplication固有のSemanticを知る必要がない。**機種固有の構造、関節角・機構寸法・姿勢状態と、各Coordinateの対応**はApplication側のModel Moduleが管理する。
- **機種・種類によって異なるPostureのData StructureはApplication Domainに属する。** `penguin_posture_t`、建設機械のLink / Joint状態等を、汎用の`render_model_t`へ統合したり、全機種共通のPosture SchemaをRendererから要求したりしない。機構寸法のような比較的固定的なParameterと、角度等の変化するPostureは、機種固有Domainで必要に応じて区別する。
- **Render ModelのCoordinate Treeは、Application固有Postureの型やFieldを知らずに、Local Translation / Rotationと親子関係を汎用的な描画配置情報として保持できる。** Postureと無関係な配置や空Coordinateも扱える。ApplicationからPostureを反映して座標を更新する場合も、Render Model側の表現は汎用Coordinate Transformのままであり、Posture Structureを複製・保持しない。この「独立」は、描画位置がPostureの値に影響されないという意味ではなく、**描画配置のRepresentation / APIが機種固有PostureのSchemaへ依存しない**という意味である。
- Application側には用途 / 機種ごとのModel Module / Object（例：`penguin_model_t`）を設けてよい。`penguin_model_posture_apply(...)`相当のOperationがPenguin固有のPostureを解釈し、対象`render_model_t`のCoordinate Transformを更新する。`penguin_posture_t`やRobot PostureのFieldはRender Modelへ持ち込まない。
- **Application固有ModelはPosture反映だけでなく、機種に意味のある操作Commandを提供する。** 例えば`link1_swing_right`等のAPIで対象Linkの動作を要求できる構成とし、対応するPosture Stateの更新とRender Modelへの反映をApplication Domainの責務に置く。操作レバー / Keyboard等の物理入力とCommandの割り当てもApplication側で扱い、EngineのRender Modelへ入力装置や機種固有動作を認識させない。Commandの引数、角速度 / 増分 / 時間の扱い、機械的制限、Posture反映のタイミングは実装時に決める。
- 同じ機種を複数描画する場合、各個体は個別のApplication状態と個別の`render_model_t`を持ち得る。機種共通のGeometry / Material / Configは共有できる。Application固有Modelが`render_model_t`を直接所有するかBorrowするか、具体的なPublic API Signatureは実装時に決定する。
- **AABBはApplication側の診断・可視化上の意味であり、Render ModelにAABB専用の表示状態、作成API、`aabb_enable()`等の固有Operationを導入しない。** Render Modelにとっては他のLine Meshと同じ描画要素として扱う。
- Application固有Modelが、どのLine Mesh群がどの部位のAABBかを把握し、Render Modelの汎用Mesh Visibility操作を使って表示・非表示を切り替える。`penguin_model_body_aabb_enable(...)`等の部位別APIを設けることは許容するが、具体的な粒度・名称はApplication側の判断とする。
- AABBの表示検証では、Geometryの**Local AABBを対応CoordinateのWorld Transformで回転・移動したBoxとして描画してよい**。必ずしも再計算されたWorld Axis-Aligned Bounding Boxを表示する必要はない。両者の意味は混同しない。
- 点群表示でも、LiDARなどの**位置・姿勢はCoordinate**、点群の頂点数・頂点座標・頂点色情報は**Point Geometry Resource**、Point Geometry参照と所属Coordinateは**Point Mesh**として区別する。点群Dataの更新だけを理由にCoordinate TransformやMesh構成を更新しない。
- **Line Geometryへの頂点単位Color導入は有力な将来改善案とするが、今回の確定実装仕様にはしない。** Voxel Grid等で大量の色付きLineを一様ColorのLine Meshに分割するとMesh / Draw数が増えるため、Point Geometryと同様にGeometry側にColorを置く案を別Workで検討する。現行Line MeshのColor FieldやShaderを今回直ちに変更しない。

### Context

Render ModelにAABB表示を一律に管理させる案や、Applicationが表示要求時にGeometryからLine Meshを都度生成する案が出た。しかし、AABBはRendererの普遍的なModel Semanticではなく、PenguinのBody / WingなどApplication側で選択する可視化対象である。Engine側へAABB専用機能を足すと、通常のLine Mesh描画と二重の描画経路・APIを持つことになる。

また、Robotの姿勢状態には`link1_angle`、`link2_angle`等の機種固有情報があり、これらはRobot個体ごとに異なる。`link1_length`等は構造的・幾何的パラメータであり、実際の運動学とCoordinateの対応はApplication固有のModel Moduleだけが理解できる。機種ごとに関節数・動作方向・機構寸法・可動範囲が異なるため、共通のPosture表現をRender Modelへ組み込むことは適切でない。一方、描画用Coordinate Treeはそれらの差異に依存せず、同じTranslation / Rotation / Parent関係という汎用Representationで完成した描画配置を保持できる。

さらに、建設機械等の操作を想定すると、姿勢Snapshotを`posture_apply`で反映するだけでは、操作レバーから「Link 1を右へSwingする」といった機種固有の動作を直接要求しにくい。入力装置のSignalと機種固有のCommandをApplicationで対応付け、Postureの変化をRender ModelのCoordinateへ反映できる必要がある。

LiDAR Point CloudやVoxel Gridの可視化も検討した。点群のData更新をModel構造変更と同一視しないこと、Voxel毎に異なる線色を出すため大量のLine Meshが必要になる現行形式の制約を、将来のLine Geometry改善候補として把握した。

### Rationale

- Applicationの機種固有SemanticをRendererへ逆流させず、Render Modelを再利用可能な描画構成とする。
- Robot PostureをApplication側のAuthorityとし、Render ModelのCoordinate Transformはその可視化結果として更新できる。意味を持つ元状態と描画表現を重複した正本にしない。
- Render Modelが機種固有PostureのField / Typeを知らなくても配置情報を保持・照会できるため、特定機械の運動学に依存しない汎用Rendererを維持できる。
- Posture Snapshot反映と、操作レバーなどから発生する機種固有の動作Commandを、Application側の明示的な操作として提供できる。Input Mappingと描画用Coordinate変更を直接結び付けず、機械固有の動作SemanticsをApplication Modelへ閉じられる。
- AABBは通常のLine Meshと共通の描画経路を利用でき、専用Renderer Object / AABB Flag / 特殊Mesh Categoryを増やす必要がない。
- 部位単位の可視化操作をApplicationに置くことで、個別Geometryの診断意図を自然なApplication APIへ閉じられる。
- Local AABBを回転したBoxとして表示すれば、Transform Treeの動作確認を直接行える。
- LiDARの動的Point DataとCoordinate Treeの位置姿勢を別々に変更・管理でき、Modelを再構築する理由を減らせる。
- Voxel Gridで多数の色付きLineを扱う場合、頂点色をGeometryで保持すればMesh / Drawの過剰分割を避けられる可能性がある。まず将来のResource / Shader設計課題として分離する。

### Considered / Rejected or Deferred Alternatives

- **`render_model_t`へAABB専用表示Option / APIを設ける。** 特定Applicationの診断Semanticを汎用Engine Objectへ持ち込むため採用しない。
- **ApplicationへAABB専用の新規Geometry / Mesh生成を描画切替のたびに要求する。** 利用側APIが複雑になるため、既存Line MeshのVisibility制御を利用する方向とする。ただしAABB用Resourceをいつ用意するかは実装時に決める。
- **AABBのために必ずWorld AABBを再計算する。** 初期の姿勢検証にはLocal AABBをTransformした表示で足りる。厳密なWorld AABBが必要な用途は別途指定する。
- **Render ModelへRobot JointやPenguin部位のSemantic、機種共通のPosture Structure、`link1_swing_right`等の機械操作Commandを持たせる。** EngineがApplication固有の運動学 / Link識別 / 操作意味を知るため採用しない。
- **操作レバー等のInput SignalからRender ModelのCoordinateへ直接変換する。** 機種固有の動作・Postureの意味が入力処理とRender Model APIへ散在するため、Application固有ModelのCommand / Posture反映経路を利用する。
- **LiDAR点群更新時にMeshやCoordinateを必ず作り直す。** 更新対象はGeometry Dataなので不要とする。
- **現行のLine Mesh一様色方式をVoxel Grid用にそのまま大量Meshへ拡大する。** 性能と管理コストの懸念があり、頂点Color方式を今後比較する。

### Consequences

- Application側に`penguin_model`等の固有Model Moduleの導入を検討・実装する。`penguin_model_t`のField、`render_model_t`とのOwnership / Borrow、Posture / AABB API Signatureはまだ決まっていない。
- `posture_apply`に加えて、`link1_swing_right`等の**機種固有Command API**をApplication ModelのInterface候補とする。Commandは機種固有状態の変更を意味し、描画側には汎用Coordinate操作だけを要求する。実際にPostureをどのObjectが所有するか、CommandとApplyを同時 / 分離実行するか、動作量 / 制限 / 時間積分のSemanticsは今後設計する。
- Model Config / `render_model_t`の設計で、機種固有Postureの型・Fieldを必要条件にしない。`render_model_t`はGenericなCoordinate配置だけで有効に成立する。
- Render ModelはMeshの汎用Visibility操作と、Coordinate Transformの取得・変更に必要なAPIを提供する方向とする。どのMeshがAABBかという意味や部位別まとめ方はApplicationが保持する。
- AABB Geometry生成は既存の`geometry_conversion`等の責務に従い、異なるTopologyのRender Resource同士へ直接依存を設けない。AABBをどの段階でLine Geometry / Line Meshに変換するかはApplication Integration時に決める。
- Point Geometryの動的更新、Line Geometryの頂点Color対応、Voxel Grid RepresentationおよびDraw BatchingはModel Config / Constructorの完成条件にしない。
- Resource LifetimeのApplication Contractは、Modelが別個のResource Lifetime Authorityを作らない前提で維持する。

### Revisit Conditions

- AABBや他のDiagnostics描画に、Application固有Modelだけでは扱いにくい共通Operationが多数現れた場合。
- Application固有Model間で明確に同一のPosture-to-Coordinate変換機能が複数発生した場合。
- LiDAR / Voxel Grid等の大規模可変Geometry更新・Draw最適化要件が具体化した場合。
- 運動学のAuthorityがApplicationから独立したPhysics / Robotics subsystemへ移行する具体的要件が生じた場合。

### Related Decisions / Documents

- 2026-09-12「Application↔Engineの当面の論理boundaryをapplication.h/.cとする」
- 2026-09-12「異なるGeometry topology間の変換は独立conversion moduleへ置く」
- 2026-10-17「すべてのMeshを非共有のRender Modelへ所属させ、Coordinateに描画姿勢のAuthorityを集約する」
- `design_notes.md` — Mesh / Model / Coordinate / Render Packet Architecture
- `glce_near_term_todo.md` — Renderer / Model Integrationおよび将来のPoint / Line Geometry Work

---

## Decision: Render Model Configを独立Moduleに集約し、具体的なInitialize APIを設ける

**Status:** Partially Superseded（Model Configの独立Lifecycleは維持。Mesh Config型・Lifecycleの所属は2026-10-27、Model Configの名称と役割の明確化は2026-10-28 Decisionで更新）  
**Update (2026-10-28):** 旧`render_model_config_t`は、Mesh Resource Name、Coordinate Hierarchy、各Meshの組付先Coordinateを記述する「組立図」として`model_assembly_config_t`へ改名する方針とした。独立したOwned Config Lifecycleは維持し、Mesh単体ConfigのSemantic OwnerをMesh Moduleとする2026-10-27 Decisionも維持する。  
**Update (2026-10-27):** Mesh固有Configは`resources/meshes/xxx_mesh.h/.c`へ移す。Model ConfigはMesh Config配列とCoordinate ID配列を所有するが、Mesh Config型のSemantic Ownerではない。Engine内のModel Config配置も将来移行する。
**Date:** 2026-10-18  
**Scope:** Render Model Config / Config Lifetime / Module Boundary / API Simplicity

### Decision

- `render_model_config_t`、Coordinate Config、Shader別Mesh Config型とそれらの構築・解放APIを、`render_model/config/`配下の`render_model_config.h/.c`へまとめる。Runtime Modelの`render_model.h/.c`には、Configの具体的なStorage / Owned String操作を持ち込まない。
- `render_model.h`のConstructor等は`render_model_config_t*`をPointerとして扱うため、必要に応じてForward Declarationで型依存を表現する。
- Model Configにも明示的な`render_model_config_initialize()` / Deinitializeを設ける。Countと配列Pointer群を受け取るため引数は多いが、単なる引数削減のために`render_model_config_desc_t`等の追加Descriptor型は設けない。
- Resource Name等の`choco_string_t`を持つUntextured Mesh Configには、Stringを構築・破棄する独立したInitialize / Deinitializeを提供する。一律のAPI形状を揃えることを目的に全Configへ同じ処理を強制しない。
- `render_model_config`は外部Model Configuration Fileそのものではない。C側のOwned Config / Model構築経路を先に成立させ、File Parser / LoaderとExternal Formatは後続Workに残す。
- Configで受理するRotationは`0〜360`度とする。External File由来浮動小数点のNaN / Infの検証責務はLoader側のExternal Trust Boundaryに置き、Config Initializerへ機械的に重複させない。

### Context / Rationale

Sample Robotの構築で、各Untextured Mesh Configが複数のOwned Stringを保持し、初期化途中のCleanupも必要になることが明確になった。一方、`render_model.h`へConfig / Runtime型と両者のAPIを集約し続けると、独立したOwned ConfigurationのLifecycleとRuntime ModelのLifecycleが混在する。

そこでConfig Moduleを独立させる。ただし一つのConfigを構築するためにCount / PointerをまとめるだけのDescriptor Structureを別途導入すると、類似したField定義と型の往復が増えて見通しが悪くなる。GLCEでは意味を持たない新たなAbstractionを引数の数だけを理由に増やさず、Operation Contractの明確な通常の引数を採用する。

### Alternatives / Consequences

- `render_model_config_t`だけを`render_model.h`へ残す案は、Config自身のDeinitialize / Validation / Owned StorageのSemantic OwnerがConfig Moduleに属するため採用しない。
- Init専用Descriptorを追加する案は、Borrowed InputとOwned Configの区別を型で表現できる利点がある一方、現時点ではField重複とAPI構造の複雑化に見合う必要性がないため採用しない。
- Line / Point / UI Configの詳細InitializeやValidatorの実装は、まずUntextured MeshによるModel Import / Runtime確認後に進める。
- Config Constructor / DeinitializerのOwnership Transfer / Copy、Failure Cleanup、Output Contractの詳細は各Moduleの公開Contractと実装で定める。追加の共通Validation Policyを本Decisionに導入しない。

### Related Documents

- `glce_near_term_todo.md` — M1 / M4 / M5
- `design_notes.md` — Render Model Config / Model Import / Resource Lifecycle

---

## Decision: Model ImportをResource Dependency解決の入口とし、Model単位のReference LifecycleをRegistry Reference Countingで管理する

**Status:** Partially Superseded（Registry Reference Countingは維持。Frontend Mesh ImportとReference取得単位は2026-10-27、取得済み参照の格納先と名称は2026-10-28 Decisionで更新）  
**Update (2026-10-28):** Resource Rightの取得・返却は`model_resource_map_t`のLifecycleに結び付ける。MapはMesh Index順のResource参照を保持し、Coordinate IDは保有しない。Import成功分を追跡し失敗時にReleaseする責務は維持する。  
**Update (2026-10-27):** 現在はRenderer FrontendのMesh ImportがGeometry / MaterialのCache Hit / MissとReference取得を行い、Application Model PipelineはMesh群とCoordinate Treeを構築する。旧記述の「ModelごとにユニークResourceを必ず一参照」は現行Mesh Importの必須Contractとしない。
**Date:** 2026-10-18  
**Scope:** Model Import / Model Pipeline / Application Renderer / Geometry・Material Registry / Reference Counting / Resource Identity / Asset Location

### Decision

1. **Model ImportをResource Dependency解決の正式なOperationとする。** Applicationは`render_model_config_t`を用意してModel Importを要求するだけでよく、Modelが必要とするGeometry / Materialの一覧を事前に解析して個別Importする必要はない。Resource Nameを解決し、未登録のResourceのLoadを開始するのはModel Importの内部責務とする。これは登録済みResourceの組合せだけを生成する単なる`model_create`ではなく、実際に外部ResourceのImportを含むため、`import`という名称を採用する。
2. **正式な`renderer_frontend`を今は新設しない。** 現行`application_renderer`がModel Import / Model Releaseの公開窓口と、既存`render_resources`の長寿命Ownerを暫定的に担う。将来のRenderer Frontendへ移行した後もModel単位のAPI Semanticsを維持する。2026-10-15のFrontend直接Ownership / Stateless Mesh Renderer Targetは取り消さず、後続Workで実装する。
3. **Model PipelineをModel単位のStateless Orchestrationとして設ける。** Application Rendererから、Configに基づく各ResourceのAcquire、Model構築、途中失敗時のRollback、Model Release時の参照返却を委譲する。既存のGeometry / Material Resource Pipelineは各ResourceのLoad / Upload / Registerに引き続き使用する。Model Pipelineは長寿命RegistryやResource本体を所有しない。
4. **RegistryへのBorrowを公開しない。** Model Pipelineは、対応するRender ResourceのAcquire / Release APIからResource IDを得る。Render Resourceは自身が所有するRegistryと既存Resource Pipelineへ処理を委譲する。Registryの内部PointerやReference CountをApplication / Modelへ公開しない。
5. **ModelはResource実体ではなく参照権を持つ。** Mesh Valueは従来どおりGeometry / Material等のRegistry IDによる非所有参照を保持し、RegistryがResource Identityと実体Ownershipを保持する。Model Importの成功によってModel単位の参照権を確立し、Model Release時にすべて返却する。Applicationへ個別Geometry / MaterialのRelease列挙やConfigの再解析を要求しない。
6. **Untextured Geometry / Material RegistryにReference Countingを導入する。** 既存Resourceを取得した場合は参照数を増やし、未登録ならLoad / Registerしたうえで最初の参照を確立する。参照を返却し、Countが0になったとき、RegistryのOwnership / Resource Pipelineの既存解放経路で実Resourceを解放する。Countの値を判断するのはRegistry / Render Resource側であり、Render Model自体はCountを参照して解放要否を判定しない。
7. **Referenceの単位はModelごとの重複しないResource参照とする。** 同じModel内の複数Meshが同一Registry Resourceを使用しても、そのModelは1参照を持つ。別Modelが同じResourceを使用した場合はModelごとに1参照を持ち、最後のModelがReleaseされるまでResourceは存続する。内部の参照集合の表現・重複排除Implementationは未確定とする。
8. **Model ImportをTransactionalに扱う。** 途中で失敗した場合はそのImportで取得済みの参照を返却し、既存Modelの参照するResourceは維持する。新規ImportしたResourceも最終参照が消えれば解放される。Failure Semanticsは`validation_policy.md`に従い、`DATA_CORRUPTED`確定後の通常Rollbackは行わない。
9. **Resourceごとに相対Subdirectoryを指定する。** 1つのModel内で参照するGeometry / Materialが異なるSubdirectoryへ存在し得るため、Model Config全体またはModel Importへ単一のSubdirectoryを指定する方式は採用しない。Untextured Mesh ConfigではGeometryとMaterialそれぞれのResource NameとSubdirectoryを区別する。Asset Root / Deployment LocationのAuthorityは従来どおりApplicationに置く。
10. **Registry Keyには正規化した`Subdirectory + Resource Name`の複合Stringを使用する。** Registryの2 Field Key構造への変更は行わず、現在のStringによる検索・登録機構を再利用する。同じ正規化Keyは同じRegistry Resource Identityを表し、別Subdirectoryの同名Resourceは別Identityとする。Registry KeyとLoaderに渡す完成済みFile Pathを混同しない。

### Context

従来のApplicationは個別のGeometryやMaterialをImportし、Resource IDを取得して描画処理へ渡していた。この段階ではApplicationがResourceの利用関係を知っていたため、Release順序を明示的なApplication Contractとして成立させ、Reference Countingを追加しない判断が合理的だった。

しかし、Render ModelにCoordinate Treeと複数Meshを持たせ、Model ConfigだけをApplicationから渡してModelを構築する段階で事情が変化した。**ApplicationはModel Importの前にどのGeometry / MaterialをImportすべきかを知る必要がなく、知らないまま利用できることがModel抽象化の価値となった。** そのため、Applicationへ事前Import / 個別Releaseを要求すると、ApplicationはModelの内部Resource構成を再解析しなければならず、Config / Modelによる隠蔽が実質的に失われる。

さらに、複数Modelが同じGeometry / Materialを参照する場合、個別ModelのDestroyに連動したResource解放と、他Modelの参照存続を両立する必要がある。Renderer Lifetimeまで全Resourceを保持すれば解放時の衝突を避けられるものの、Modelが不要になってもResourceを保持し続け、Application側のModel単位Lifecycleと一致しない。Applicationが手動で利用関係を数える方式も同じ利用負担を残す。

また、Registryの従来のResource NameのみをKeyにすると、`sample_robot/part_a/base`と`robot_primitive/part_b/base`のような異なるLocationの同名Resourceを区別できない。反対に同一のAssetは複数Modelで重複Importせず共有したい。そこでSubdirectoryとResource Nameの組をLogical Identityとし、既存の単一String Key Registryを維持する方法を採用した。

### Rationale

- Applicationが必要Resourceの列挙・取得・Release手順を知る必要がなくなり、Model Import / Releaseの抽象化を保てる。
- 同じModel Configから独立した複数Modelを生成しつつ、Geometry / Materialの実体だけを共有できる。
- RegistryをResource Identity / Ownership / Reference CountのAuthorityとして維持し、Render ModelがRegistry内部情報やCPU / GPU解放の詳細を持たずに済む。
- Reference Countの0到達で共有Resourceを安全に解放でき、Renderer終了まで不要Resourceを保持し続ける必要がない。
- 既存Geometry / Material PipelineのImport Transactionと、Model単位の複数Resource Acquire / RollbackをOperationの粒度によって分離できる。
- `application_renderer`を暫定的なFacadeとして使い、将来のRenderer Frontend移行前にModelのConstruction / Lifecycleを実装・検証できる。
- Registry Entryと既存のName Search APIを複雑化せず、Subdirectory違いによるName Collisionを回避できる。
- Applicationが持つAsset Rootの配置Policyと、個々のModel Configが持つ相対的なResource Locationを分離できる。

### Considered / Rejected Alternatives

- **Renderer Lifetimeで全Resourceを保持する。** Modelを解放してもResourceを保持し続け、Model単位の自然なResource Cleanupが成立しない。Applicationが代わりに明示ReleaseするとModelの内部構成を知る必要がある。
- **Applicationによる明示的なResource Lifetime / Release順序の管理を続ける。** Model Configから依存Resourceを再走査して個別Releaseするような複雑な利用契約になり、Model Importの隠蔽を損なう。
- **登録済みIDを`id_get()`で問い合わせ、未登録を`BAD_OPERATION`とみなしてImportする。** 未登録はModel Importでは正常なCache Missであり、実際のOperation Failureと分離したい。通常の検索をエラーとして扱うAPIをそのまま流用しない。
- **`is_exist()`と`id_get()`を別々に呼ぶ。** 検索とID取得が重複するため、Reference Countを伴うAcquire Operationに統合する方が明確。Registry内の検索Helper等の実装分離は妨げない。
- **RegistryへのPointerをBorrowしてModel Pipelineから直接操作する。** Registryの内部構成とMutation / LifetimeをModel Pipelineへ露出するため採用しない。
- **ModelがReference Countを直接取得し、0なら個別Resourceを解放する。** Release可否のAuthorityをModelへ漏らし、Registryの参照状態を二重に管理するため採用しない。
- **Model Config全体またはModel Importへ単一のSubdirectoryを渡す。** 同じModelでResourceごとに別Subdirectoryが必要になるケースを表現できない。
- **Registry EntryへSubdirectoryとResource Nameを別Fieldで追加する。** 既存単一String KeyによるRegistryを変更せず、正規化Composite Keyで必要なIdentityを表現できる。
- **File Full PathそのものをRegistry Identityとする。** Application固有のAsset RootやDeployment Locationを論理的なResource Identityへ混入させる。相対Subdirectory + Nameと、Load時の完成済みPathを分離する。

### Consequences / Implementation Boundaries

- **まずUntextured MeshのGeometry / Material Registryから着手する。** Texture / UI / Line / Point等に新しいCount Semanticsを機械的に要求しない。MaterialからTextureへの参照Lifetimeは、当面既存の個別Contractを維持する。
- Render ResourceのAcquire APIは、既存Resourceの再利用と未登録時の既存PipelineによるImportを一つの正常Operationとして扱い、Resource IDを返す。ReleaseではModelが保持していた参照権を返却する。
- 既存の個別Import / Release APIが新しいReference Countを迂回してResourceを破壊しないよう、公開契約・移行順・Direct Importで取得する参照の扱いを再設計する。従来APIの廃止や改名はこのDecisionでは確定しない。
- Model Pipelineが同一Model内の参照を重複なくAcquire / Releaseできるよう、参照集合の格納場所、取得順、Cleanup順を実装時に決める。Model単位Release以外に`render_model_destroy()`だけを呼んで参照権が失われる経路を作らない。
- Referenced ResourceのIDがRegistryに再利用され得る既存モデルは維持するが、Model存続中のReference CountがそのIDの解放を防止する。Generation付きHandleは今回の前提条件にしない。
- Asset Root PolicyはApplicationに維持する。`fs_path`でのlexical path constructionと、Composite Keyの正規化規則を混同しない。`.` / `..`、空Subdirectory、区切り文字、case、Extension、Keyの衝突回避方式および入力ValidationはM1で定義する。一般用途のFilesystem Canonicalization / Symlink解決をこのDecisionで新設しない。
- Count Overflow、Reference Count 0での登録解除が失敗した場合、Importが途中で失敗した場合のRecoverable Cleanup、`DATA_CORRUPTED`に対するFail-stop、Registry Deinitialize時の未解放参照の扱いは該当ModuleのAPI Contract / Validation Policyに従い実装時に確定する。
- `render_model_config_t`およびUntextured Mesh Configの入力構築を先に完成させ、External Model Configuration File / Loaderは別Workに残す。Line / Point / UI Configの詳細もUntexturedでの動作確認後に扱う。

### Prior Decisionsとの関係

- **2026-10-17「すべてのMeshを非共有のRender Modelへ所属させ、Coordinateに描画姿勢のAuthorityを集約する」**の「参照中ResourceのLifetimeはApplication Contract」「Reference Countingを先行導入しない」を、**Model ImportでのGeometry / Material参照に関して変更する**。Model専属Mesh、Coordinate Transform Authority、RegistryのResource実体Ownershipは維持する。
- **2026-10-17「Application固有Modelが姿勢と診断描画の意味を管理し、Render Modelを汎用描画構成に限定する」**の機種固有Semantic / Command / AABBの責務分離は維持する。末尾のApplication Resource Lifetime Contractは、Model-managed Geometry / Materialについて本Decisionで置き換える。
- **2026-10-16「Render PacketをShader別Draw Collectionとし、Model連携を先に検証してからOrchestrationを抽出する」**の段階的導入を維持しつつ、Model Import Orchestrationの具体的必要性が判明したためModel Pipelineを導入する。汎用Mesh Pipeline / Mesh Registryを先行導入する判断ではない。
- **2026-10-15「Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする」**の将来Targetを維持し、現段階は`application_renderer`を暫定Frontendとする。旧Decisionの「Mesh導入だけでReference Countingを追加しない」は当時の前提であり、今回Model ImportのLifecycle要件が具体化したため局所的に変更する。
- **2026-09-12「Resource Pipelineはstateless orchestrationとして維持する」**のGeometry / Material Pipeline Contractは維持する。新Model PipelineはModel全体を扱う別粒度のOrchestrationである。
- **2026-10-09「Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する」**のMaterial→Texture直接参照に関するContractを、今回のUntextured Geometry / Material Model Acquireと同一視しない。
- **2026-08-31「Asset path policyはApplicationが所有し、Loaderへ完成済みpathを渡す」**と**2026-09-02「Geometry resource identityはRegistryが所有しCPU Geometryへ埋め込まない」**を維持する。

### Revisit Conditions

- Model内でResourceを差し替える、Streaming / Hot Reload / Shared Cache / GPU Residency管理を導入するなど、Acquire単位とRelease単位を再定義する必要が生じた場合。
- Model単位の重複排除とRegistryのReference Countingでは、大規模動的Resource管理の性能や表現要件を満たせなくなった場合。
- Asset Package / VFS / Archive / Mount Point等により、現在の相対Subdirectory + Resource NameというIdentityとLocationの関係を見直す必要が生じた場合。
- 新しい具体的なMesh種別のImportがGeometry / Material以外のResourceを含み、TextureなどのReference LifetimeもModel-managedへ移管する必要が生じた場合。

### Related Documents

- `glce_near_term_todo.md` — M1〜M5 / R2〜R5
- `design_notes.md` — Renderer Resource Domain and Frontend Migration / Mesh / Model / Coordinate / Render Packet Architecture
- `validation_policy.md` — Failure classification / Fail-stop
- `boundary_model.md` — Semantic owner / Trust Boundary / Ownership Transition


---

## Decision: Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する

**Status:** Partially Superseded（VAOのShader所有を変更。その他の歴史的再編経緯は維持）  
**Update (2026-12-01):** 旧Shader / VAOの所有関係を2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」で変更した。Resource Managerに描画Operationを持ち込まないという却下理由は維持する。現在のFrontend構造ではVAOをRender Resourceへ移管する。以下の本文は当時の設計経緯として保持する。  
**Date:** 2026-10-19（設計議論: 2026-10-18〜19）  
**Scope:** Renderer Frontend / Resource Manager / Shader / VBO Manager / VAO / Mesh Renderer / Import Pipeline / Geometry・Material Registry / Model Resource Lifecycle / Ownership / Directory Architecture

### Decision

Model ImportとRegistry Reference Countingを実装するにあたり、既存の`*_render_resource`によるResource Ownership・Import / Release・Draw・Uniform設定の混在を解消し、以下の構造へ再編する。

1. **`*_render_resource`を`*_resource_manager`へ改名し、その役割をResourceの取得・解放およびResource Storageの管理に限定する。** Geometry / Material等の`acquire` / `release`はResource Managerを入口とする。Cache Hit / Missの判定、新規ResourceのImport依頼、Registryへの参照取得・返却、最終解放に必要な調整はResource Managerが統括する。ただしReference Count値のAuthorityはRegistryに置く。
2. **`renderer_frontend`をRenderer全体の長寿命Ownerとし、Backend Context、描画種別ごとのShaderおよびResource Managerを所有させる。** Frontendは個々のGeometry RegistryやVBO Managerまで直接所有する構成へはしない。Resource ManagerはShader別Vertical SliceのResource Ownership Domainである。
3. **VBO ManagerはShaderではなく、対応するResource Managerが所有する。** Resource Managerが自身のRegistryとVBO Managerを所有することで、GeometryのGPU Allocation / Upload / FreeがShaderを経由しなくても完結できるようにする。
4. **ShaderはShader Program、VAO、Uniform関連State / Operationを所有・提供し、VBO ManagerのOwnerにはならない。** VAOを構築するときはResource Managerが管理するVBOをBorrowして利用する。ShaderからResource Manager側への必要な依存を許容し、**Resource ManagerからShaderへの逆依存は設けない**。BorrowをObject内に保持するかConstructor時だけ使用するか、具体的Interfaceは実装時に定める。
5. **`*_mesh_renderer`はStatelessな描画専用Moduleとする。** ShaderおよびResource Managerを必要な描画Operationの間Borrowする。Draw RangeやMaterial等のResource解決はResource Managerから行い、Shader Program / VAO Bind、必要なUniform適用、Backend Drawを組み合わせる。長寿命Resourceを所有せず、Resource Acquire / Releaseを担当しない。
6. **Draw操作をResource Managerへ持ち込まない。** 旧`*_render_resource_draw()`はMesh Rendererへ移す。旧`view_matrix_set()`、`projection_matrix_set()`、Lighting関連の`xxx_set()`はResource Managerの役割ではない。Frame / View / Projection / Lighting等の上位設定窓口はRenderer Frontendに配置する方向とし、個々のUniform SetterはShaderへ残す。最終的なState保存場所、更新タイミング、Drawとの関係は実装時に確定する。
7. **既存Resource PipelineをImport目的に限定した`Import Pipeline`として維持し、Resource Managerの下位に配置する。** Geometry / Material等の新規Resourceについて、File Load、CPU Resource構築、GPU Upload、RegistryへのOwnership Commitに至る短命なImport Transactionを組み立てる、**Stateを持たないOperation Module**である。Import PipelineはShader / Registry / Resource Manager等の長寿命Objectを所有しない。現行PipelineのRelease操作はResource Manager側のRelease経路へ移す方向とする。
8. **Resource ManagerのAcquireは、新規Importと既存Resourceの参照取得を同一の上位Operationとして扱う。** RegistryはResource Identity、実Resourceの長寿命Ownership、およびReference Countの唯一のAuthorityである。新規登録時は最初の参照を成立させ、既存取得時は参照数を増やし、Releaseで0になれば実Resourceを解放する。具体的な内部API SignatureとCommit / Rollback順序は未確定とする。
9. **Geometry RegistryのReference Countingは4種類（Line / Point / UI / Untextured）すべてへ適用する。** Untextured Material RegistryもModel Importに必要な対象とする。これは「Model単位のReference Right」を導入する上位判断の具体化であり、Texture Registryへの同時導入は自動的には要求しない。
10. **Model PipelineはResource Managerの下位へ移動させない。** Model単位のResource Dependency解決、同一Model内での重複排除、Acquire済みReferenceのRollback、Model構築、Release調整を行う別粒度のStateless Coordinatorとする。Application / ModelからGeometry RegistryのPointerを直接利用する構造にはしない。
11. **本DecisionはTarget Architectureであり、2026-10-19時点で実装完了したという意味ではない。** 既存`application_renderer` / `*_render_resource` / Shader / Pipeline / Registryの変更は段階的に行い、各WorkでOwnership / Borrow / Result / Validation / 既存Drawの動作を確認する。

#### Target Ownership / Dependency（Untextured Meshの例）

```text
Renderer Frontend                         [Owner of renderer-lifetime objects]
│
├── Renderer Backend Context              [Owned]
│
├── Untextured Mesh Resource Manager      [Owned]
│   ├── VBO Manager                       [Owned]
│   ├── Geometry Registry                 [Owned]
│   └── Material Registry                 [Owned]
│       
│   Import Pipelines                      [Stateless subordinate operations]
│       ├── Geometry Import Pipeline
│       └── Material Import Pipeline
│
└── Untextured Mesh Shader                [Owned]
    ├── Shader Program                    [Owned]
    ├── VAO                               [Owned]
    └── Uniform-related state
          │
          └── Resource ManagerのVBOへアクセス [Borrow / operation dependency]

Untextured Mesh Renderer                  [Stateless]
    ├── Shader                            [Borrow]
    └── Resource Manager                  [Borrow]

Model Pipeline                            [Stateless model-level coordinator]
    └── Resource ManagerのAcquire / Releaseを使用
```

図のImport Pipelineは長寿命Owned Fieldではなく、**Resource Managerの下位に属するStatelessな処理Module**を示す。`Import Pipeline`がRegistryへ直接Registerするか、Resource ManagerにCandidateを返してRegisterを委譲するかは、Ownership TransferのAPI設計時に判断する。

この構造での基本的な依存方向は以下となる。

```text
Renderer Frontend → Resource Manager → Registry / VBO Manager / Import Pipeline
                  → Shader → (Resource Managerが管理するVBOへの限定的Borrow)

Mesh Renderer → Shader + Resource Manager
Model Pipeline → Resource Manager

Resource Manager -X→ Shader
Registry         -X→ Shader
Import Pipeline  -X→ 長寿命StateのOwnership
```

このため、**ShaderがResource Managerを利用することや、Mesh RendererがResource Managerを利用すること自体は不自然な依存ではない**。不適切なのは、Resource ManagerにDraw / Shader Bind / VAO Bindのような描画Operationまで混入させることである。

### Context / 議論の経緯

本Decisionは初めから一度で決まった構成ではない。Model Importに対応するResource Lifetimeを検討する過程で、RegistryのAPI、Pipelineの役割、Render ResourceのOwnership、ShaderとVBO / VAOの関係を順に再評価した。以下は、その議論で採用・修正・却下された考えを時系列で記録する。

#### 1. 出発点: Model Importによって、Resourceの参照取得と実体登録を分ける必要が生じた

従来、ApplicationはGeometry / Materialを個別にImportし、必要な間保持し、不要になったら個別Releaseできた。この構造なら、利用側がResource Lifetimeを直接管理できる。

しかしRender Modelは複数のMeshとCoordinate Treeを所有し、Model Configから依存するGeometry / Materialが決まる。Modelの利用者が毎回Configの内部Resourceを列挙して事前Importしたり、Model Releaseの際に個別解放したりする方式では、Model Importの抽象化が成立しない。

そこで、同一Modelが同じResourceを複数Meshから参照しても1つのReference Rightを持ち、別Modelはそれぞれ独立のRightを持つ方式を採用した。RegistryがReference Countを管理する方向は、2026-10-18「Model ImportをResource Dependency解決の入口とし、Model単位のReference LifecycleをRegistry Reference Countingで管理する」で先行して確定している。

この時点では、Render ResourceとGeometry / Material PipelineおよびRegistryに`acquire` / `release`を追加する方法を検討していた。

#### 2. Registry `register/unregister`をPrivate化し、`acquire/release`へ統一する案

最初は、`acquire_existing`と`acquire_new`を分けて呼び出す案も検討した。しかし、この設計では上位Callerが「既存か新規か」を判定する必要があり、`acquire_new`が実質的に`register`の改名となる危険があった。

これに対して、Geometry PipelineとGeometry Registryでは`register` / `unregister`をPrivateまたはInternal Operationとし、上位からは`acquire` / `release`で利用する方が分かりやすい、という提案が出た。

この議論で得た重要な判断は、**Resourceの利用者にCache Hit / Missを判断させないこと**である。一方で、Registry内部には「既存Entryへの参照追加」と「未登録ResourceのOwnership Transfer」という異なる内部操作が残る。これらをどのFunction Signatureで表すかは別問題であり、上位APIを一つにするためにすべての内部操作を無理に一関数へ統合することは要求しない。

また、別Translation UnitのImport Pipelineから呼ぶ`register`はCの`static`なPrivate Helperにできない場合がある。**Applicationから公開しないことと、Module内部専用APIとして利用できることは区別する**。最終的なInternal Header / Function Scopeは後続Workで決める。

#### 3. 「Geometry Pipelineは実は不要ではないか」という疑問

`render_resource`は既にShaderとRegistryを所有していた。Geometry Pipelineが行っている処理の多くは、その2つのObjectを受け取り、LoaderでGeometryを作り、Shader経由でVBOへUploadし、Registryへ登録するものであった。

したがって一度は、Geometry Pipelineを廃止してImport TransactionをRender Resourceへ内包する案が有力になった。実際に、独立したModuleが必要かどうかは、処理量よりも責務と依存関係で決まる。

しかし検討を進めると、Geometry Pipelineは単なるForwarderではないことが確認された。

```text
Load
  ↓
CPU Geometry Construct
  ↓
GPU Upload
  ↓
Registry Ownership Commit
  ↓
Failure時のTemporary Resource Cleanup / Rollback
```

Import完了前のTemporary Owner、GPU Uploadの失敗、RegistryへのOwnership Transfer等を扱う**短命なTransaction**としての責務は存在する。このため、Pipelineを廃止することだけを目的とした統合は行わず、最終的にImport専用Moduleとして存続させる方向になった。

ここでの判断は「すべてのPipelineを永久に独立Moduleとして維持する」ことではない。現在のResource Importでは、独立したTransactionを持つだけの意味があるということである。今後、実処理が消えて単なるForwarderになった場合は見直し得る。

#### 4. 問題はPipelineの有無だけではなく、Render Resource内で異なるOperationが混在していることだった

既存`untextured_mesh_render_resource`は概ね次のOwned Fieldを持っていた。

```c
struct untextured_mesh_render_resource {
    untextured_mesh_shader_t* shader;
    untextured_mesh_geometry_registry_t* geometry_registry;
    untextured_material_registry_t* material_registry;
};
```

一方、API群はImport / Release、Draw、`view_matrix_set` / `projection_matrix_set` / Lighting関連Setters、Create / Deinitialize / Validation等の異なる責務を含んでいた。

ShaderとRegistryを同一Objectが所有することは当時のVertical Sliceとして合理的だった。しかし、Model単位のAcquire / Releaseを増やしていくと、Storage管理と描画Operationが同一Moduleに置かれている違和感がより明確になった。

ここで**Render Resourceをただ廃止してFrontendへすべての処理を移すのではなく、Resourceの管理責務を独立させる**案が出た。

#### 5. Render ResourceをResource Managerとして残す案

`render_resource`が現にGeometry RegistryとMaterial Registryを所有しているなら、同一DomainのResource Acquire / Releaseを担当させることは自然である。

そこで、旧`*_render_resource`を廃止するのではなく、**`*_resource_manager`へ役割を再定義して残す**方針を採用した。これは旧Objectを名前だけ変えるという意味ではない。

```text
旧 Render Resource:
    Shader Ownership
    Geometry / Material Registry Ownership
    Import / Release
    Draw
    View / Projection / Lighting Set

新 Resource Manager:
    Geometry / Material Registry Ownership
    VBO Manager Ownership
    Resource Acquire / Release
    Resource Lookup / Storage Operation
    Import Pipeline Orchestration

別のOwner:
    Renderer Frontend → Shader Ownership / Frame-level Orchestration
    Mesh Renderer    → Stateless Draw
    Shader           → Program / VAO / Uniform
```

これにより、2026-10-15の「Renderer FrontendがShader / Registryをすべて直接所有し、中間の長寿命Ownerを持たない」という方針を修正することになった。

#### 6. ShaderをFrontendが直接所有し、Resource ManagerがShaderをBorrowする初期案

Resource ManagerからShader Ownershipを外し、FrontendがShaderを所有する案をまず検討した。既存ではVBO ManagerがShaderにあるため、Resource ManagerはGeometryのUpload / FreeにShaderを必要とする。

この段階では、次の依存関係を想定していた。

```text
Frontend
    ├── Shader [Owned]
    └── Resource Manager [Owned]
           ├── Shader [Borrowed]
           ├── Geometry Registry [Owned]
           └── Material Registry [Owned]
```

この方式も成立する。LifetimeはFrontendが統括すればよく、Resource ManagerがShaderをBorrowしてVBO操作を行える。しかし、**Resource Storageの管理がShaderの存在に依存する**という本質は残る。Geometry Registryが最終解放時にShaderを必要とする従来の依存も残る。

このため、VBO Managerそのものをどこが所有すべきかを再検討した。

#### 7. VBO ManagerとVAOを両方Resource Managerへ移す案

VBO ManagerはGPU Bufferの確保・Upload・解放に関わり、Geometry Resource StorageのManagerとして自然である。ならばVBO Managerだけでなく、密接に関係するVAOもResource Managerへ移すことができるのではないかと考えた。

この案にはShader ProgramとGeometry Storageを分離できる利点がある。しかし、**`shader_vao_bind()`がResource Manager側へ移る**ことが問題になった。

VAOはVertex Attribute / VBO Bindingの情報を管理するが、VAO BindはResourceのImportやReleaseで使うだけの操作ではない。実際にはDraw時のGPU State切替に直接使用する。

Resource Managerを「Resourceを取得・解放・操作する管理Module」と定義したのに、そこへ描画のための`vao_bind()`だけが残るのは責務として異質だった。

この観察から、**GPUに関係するObjectをすべてResource Managerへ入れることが正しいわけではない**と判明した。Owned Objectの分類は、実際にそれを利用するOperationの意味に従わせるべきである。

#### 8. VBO ManagerだけResource Managerへ移し、VAOはShaderに残す最終案

次に、VBO ManagerをResource Managerに所有させ、ShaderからはVBO ManagerのOwner Fieldを除き、VAO / Program / Uniformを残す案を検討した。

これはVBO ManagerとVAOの間に依存があるから所有者も同じでなければならない、という前提を外したものである。

VAO初期化では、対象VBOをBindした状態でVertex Attributeの設定を行う必要がある。OpenGL 3.3の現在のBackendでは、`glVertexAttribPointer()`がその時点のArray Buffer BindingをVAOのAttribute Stateへ取り込む。そのため、ShaderがVAOを構築するときにResource ManagerのVBOを一時Borrowすれば、ShaderがVBO Managerを所有しなくても成立する。

```text
Resource Manager create
    └── VBO Manager create
              ↓
Shader create
    ├── Shader Program create
    └── VAO create
          ├── VAO Bind
          ├── Resource ManagerのVBOをBind
          ├── Vertex Attribute Setup
          └── Unbind
```

その後のDrawではShaderが保持するVAOをBindすればよく、Resource Managerへ`vao_bind()`を押し込む必要がない。

一方、Resource Managerは自ら所有するVBO Managerを使ってUpload / Freeを実施できる。**Resource ManagerがShaderをBorrowしなければならない理由がなくなり、依存方向が単純になる**。

この時点で「ShaderがResource Managerに依存する」「Mesh RendererもResource Managerを利用する」という構造を採用した。Resource ManagerはResourceへの正規アクセス窓口であるため、それを描画側が利用すること自体は自然と判断した。

#### 9. Geometry Pipelineを`Import Pipeline`と呼び、Resource Manager配下へ移設する案

最後に、Pipelineの位置付けを再検討した。従来の`resource_pipelines`はGeometry / Material / TextureのResource構築を行っていたが、その名前だけでは、どの長寿命Ownerの下でどのOperationを担当するのかが分かりにくい。

新しい分割では、Resource Managerに外から見えるAcquire / Releaseの入口があり、RegistryにResource Identity / Reference CountのAuthorityがあり、Import Pipelineは未登録Resourceの構築だけを担当する。したがって、**Pipelineを`Import Pipeline`へ改名し、Resource Managerの下位へ配置する**のが自然であると判断した。

```text
Resource Manager.acquire()
    │
    ├── Registryに存在する
    │     └── Reference Count増加、既存ID返却
    │
    └── Registryに存在しない
          └── Import Pipeline
                ├── Load / Generate
                ├── CPU Resource Construct
                ├── GPU Upload（必要な場合）
                └── RegistryへのOwnership Commitに必要な結果を成立させる
```

このときImportは「Fileから読み込む」という狭い意味だけには限定しない。Vertices、AABB、Solid Color等から新しいResourceを構築し、Resource Manager管理Domainへ取り込むOperationも含み得る。各Import Methodの正確な対象はModuleごとに決める。

Import Pipelineに既存Release経路を残してAcquire / Releaseの入口を分散させず、上位からのReleaseはResource Managerで受け付ける。Registryによる実体解放とTemporary Import CandidateのCleanupは別Operationである。

**Directory配置とOwnershipは同じ意味ではない。** Import PipelineはResource Managerの下位Moduleとして配置するが、長寿命Ownerとして保持されるObjectではなくStatelessなFunction群のまま扱う。

### Rationale

#### Resource ManagerをShader別Resource Domainの管理単位とする

- Shader別Vertical SliceごとのRegistry / VBO Managerを一つの管理Domainへまとめられる。
- Renderer FrontendがすべてのRegistry / VBO Manager / Import処理の具体構造を直接知る必要がなくなる。
- Resource Acquire / Releaseの正常なCache Hit / Missと参照の管理を、Application / Modelから隠蔽できる。
- Model Importが個別Registry Pointerや内部Reference Countを知らずにResource参照権を取得・返却できる。

#### VBO ManagerのOwnershipをShaderから分離する

- VBO AllocationはGeometry Storageの一部であり、Resource ManagerがLifecycleを管理するResourceと整合する。
- Registryの最終解放にShader Pointerを要求しない構造を実現できる。
- ShaderのCreate / Destroy、Program / Uniform設定と、GeometryをUpload / FreeするOperationを分離できる。
- ShaderにはVAOを残し、Draw時のVertex Input State Bindingを自然なAPIへ配置できる。
- OwnershipとBorrowを区別することで、VBOとVAOに関係があっても一方が他方を所有する必要はない。

#### Resourceの使用とLifecycleを別Moduleへ置く

- Resource ManagerはResource Lifecycle、Mesh RendererはDraw、ShaderはProgram / VAO / Uniform、Frontendは全体のCompositionという責務をそれぞれ持てる。
- `resource_manager_vao_bind()`のような、管理Moduleの意味と異質なAPIを生まずに済む。
- Resource ManagerからShaderへの循環・逆依存を避けられる。
- Mesh Rendererは描画に必要なResource LookupをRMから受け、実体Ownershipを持たない。

#### Import Pipelineを下位のStateless Transactionとする

- Load / CPU Resource生成 / GPU Upload / Failure Cleanupという独立したTransactionを残せる。
- Pipelineを削除しただけで同じTransactionをResource Managerの大きな関数へ埋め戻すことを避けられる。
- ImportとReleaseの意味を分離し、PipelineをResourceの取得・解放の公開窓口にしなくて済む。
- 将来Import方法が増えても、Resource Managerの長寿命StateとImporterの一時作業を分けられる。

### Considered / Rejected or Revised Alternatives

#### A. RegistryとPipelineの両方へ一律に`acquire/release`を設ける

初期案として、PipelineとRegistryの双方に`acquire` / `release`を追加し、`register` / `unregister`を内部化する方法を検討した。Reference CountをRegistryに置く点は適切だったが、上位のAcquire / Releaseを誰が統括するかを先に決めないと、複数の公開入口ができ、Resourceの存在判定やLifetime Authorityを利用者が意識することになる。

採用したのは**Resource Managerが上位Operationの入口となり、RegistryがCountを管理する**という役割分担である。Registry内部にどの補助関数を設けるかは別判断とする。

#### B. Geometry Pipelineを廃止してRender Resourceへ全面統合する

Import Transactionには独立した処理責務があり、すべてをOwner Moduleへ集約することは必ずしも単純化にならない。最終的にImport専用Pipelineとして残す方針とした。

#### C. FrontendがShader / Registry / VBO Managerをすべて直接所有する

2026-10-15には、余計な長寿命Wrapperを増やさないことを重視していた。しかしModel単位のReference Lifecycleが具体化すると、Geometry / MaterialのAcquire / Releaseを担う管理Domainに意味が生まれた。`Resource Manager`は単なるWrapperではなく、RegistryとVBO ManagerのOwnerでありLifecycle Operationの入口であるため、Frontendが直接すべてを所有する構造は修正する。

#### D. Resource ManagerがShaderをBorrowし、ShaderがVBO Managerを所有し続ける

OwnershipだけFrontendへ移し、GPU Storage管理のためにRMがShaderを借用する案も成立する。しかしGPU GeometryのUpload / FreeがShaderに依存し、Registryの解放処理もShaderと結びついたままになるため、今回のTargetとしては採用しない。

#### E. VBO ManagerとVAOを両方Resource Managerへ移す

VAO BindがDrawに属するため、管理Moduleへ描画State Operationが混入する。VBOとVAOの物理的な関係だけでOwnerを一致させる必要はなく、VBOはRM、VAOはShaderに分ける方針とした。

#### F. VBO ManagerをShaderへ残す

ShaderがVAO / VBOの両方を所有する構造は局所的で、依存関係がModule内に閉じるメリットがある。しかしReference Countに伴うVBO Allocationの最終解放をRMで管理するにはShaderへ依存する必要が残る。Shader→RMの限定依存を受け入れてStorage Ownerを揃える方が、今回の責務分担と一致する。

#### G. Mesh RendererをStateful Objectにする、またはAcquire / Releaseを担当させる

描画中に借用できるShader / Resource Managerがあれば、現時点のDraw Operationは長寿命Stateを持たずに成立させられる。Resourceの取得・解放を加えると描画とStorage Lifetimeが混在するため採用しない。

#### H. Model PipelineをResource Manager内部へ取り込む

Model Pipelineは複数Resourceの依存解決とModel全体のRollbackを担当するため、Geometry / Material単位のImport PipelineとはOperation粒度が異なる。一つのRMに属するImport処理ではないため採用しない。

### Consequences / Migration Contract

#### 1. Create / DestroyとBorrow Lifetime

概念的な生成順序:

```text
Renderer Backend Context create
       ↓
Resource Manager create
       └── VBO Manager / Registry create
       ↓
Shader create
       └── Resource ManagerのVBOを利用してVAO構築
       ↓
Renderer Frontendとして利用可能な状態を成立させる
```

概念的な破棄順序:

```text
Shader / VAO destroy
       ↓
Resource Manager deinitialize
       ├── Registry内のOwned Resource解放
       └── VBO Manager destroy
       ↓
Renderer Backend Context destroy
```

Resource ManagerはShaderがVAOを保持する間、必要なVBOのBackend Object IdentityとBorrow Contractを維持する。GPU BufferのRecreate / Hot Reload時にVAOを再構築するか、Buffer Bindingがいつ無効になるか等の詳細は今回の決定に含めない。

Shaderが`resource_manager_t*`を長期Borrowするか、VAO初期化中にVBO Manager等へ一時的にアクセスするかは未決とする。**ShaderがVBO Managerを所有しないこと、Resource ManagerがShaderへ依存しないこと**が確定要件である。

#### 2. Resource ManagerのAPI責務

- `geometry_acquire` / `geometry_release`、必要なMaterialの`acquire` / `release`に相当する上位APIを提供する。
- 既存ResourceではCountを増やして同じResource IDを返す。未登録ならImport Pipeline等によって新規Resourceを作り登録する。
- Resource IDに対するGeometry Draw Range / Material等のGetterを描画用に提供する。ただしRegistry Pointerそのものを上位へ露出しない。
- Import Pipelineが内部的にRegistryへ直接登録する方式と、RMが登録を実行する方式は引数・Ownership Contractと合わせて決める。
- `register` / `unregister`のPrivate / Internal Scopeは実際のTranslation Unit構成と一致させる。
- 旧`render_resource`のDraw / View / Projection / Lighting SetterをそのままResource Managerに残さない。

#### 3. Reference Countingの適用範囲

- **Line / Point / UI / Untextured Geometry Registryの4種類**にReference Countingを導入する。
- **Untextured Material Registry**にもReference Countingを導入する。
- Reference CountのAuthorityはRegistry。Modelは自身が保持するResourceごとの参照権を管理するが、Registry内Count値を複製しない。
- 参照中のResourceをFinal Releaseで破壊しないため、ReleaseはCounterとResource RegistrationのState Transitionとして設計する。
- Texture Registry、将来のTextured Materialに同じCountを直ちに要求しない。必要になったとき、参照関係ごと判断する。

#### 4. Import PipelineのDirectory / API

- `Import Pipeline`をResource Managerの下位として表現できるDirectory構成へ移す。
- Geometry / Material / Texture等のPipelineは、実際にそれを所有・管理するVertical Sliceとの対応に従って配置する。UIのTexture Pipeline等で複数の管理Domainから利用される具体的関係があれば、Source Auditで確認して配置を決める。
- PipelineはStatelessであり、Object Create / Destroyを持つ長寿命Ownerにはしない。
- `import_from_file`、`import_from_vertices`、`import_from_aabb`等、入力方式ごとのMethod差は維持してよい。ImportをFile Parsingだけに限定しない。
- `release`は上位RMに集約する。Import完了前Temporary CandidateのRollbackと、登録後ResourceのFinal Releaseは明確に区別する。

#### 5. 描画Operationの移設

- 旧`*_render_resource_draw()`は対応するStateless Mesh Rendererへ移す。
- Mesh RendererはShader / RMをBorrowし、Geometry Draw Range、Material等を解決してDrawする。
- Shader Program / VAOのBindと個別Uniform SetterはShader側で提供する。
- FrontendはView / Projection / Lighting等の上位操作の入口となる方向。ただしUniformの更新時点・Frame Stateの具体的Owner・FrontendとMesh Renderer間のInput Contractは後続設計で確定する。
- Geometry→AABBのようなGeometry ConversionはDrawでもResource Lifetimeでもないため、責務の所有先を個別検討する。単純にRMへ移設しない。

#### 6. 段階的実装と既存Decisionの扱い

- 既存`application_renderer`や`*_render_resource`が現に所有しているResourceを移行途中で二重所有しない。
- Frontend / Resource Manager / ShaderのOwner移管、VBO Manager移動、Draw / Setter分離、Refcount追加、Model Import接続は、レビュー可能な小さなWorkに分割する。
- 4種類のGeometryは対象とするが、一つのCommitで4種類を無条件に同時変更することまでは要求しない。
- 各WorkでCreate / Destroy、Error Conversion、Partial Failure Cleanup、Validation、既存描画の回帰を確認する。
- 参照Countの更新、Registry登録時のOwnership Commit、VBO AllocationのFinal Free、Model ImportのRollback等は`validation_policy.md`と既存のFunction Phase Contractに従って詳細化する。
- Renderer Frontend導入の前倒しによって、2026-10-18の旧Model Import Decisionにある「Frontendは今は新設せず`application_renderer`を暫定Ownerとする」「Untexturedから先にRefcountを入れる」という作業順の判断を更新する。Model単位の参照権と自動Resource解決という本質的Semanticsは維持する。

### Prior Decisionsとの関係

#### 2026-09-12「TopologyごとのRender ResourceをRenderer resource ownership rootとする」

この当時は、Topology / Shader単位にShaderとRegistryをまとめ、Applicationから内部Resource Managementを隠すことが主目的だった。**Shader別Vertical Sliceの局所性は維持する**が、当時の`render_resource`をImport / Release / Drawの混在したObjectとして維持することはしない。2026-10-15の再編を経て、今回の`resource_manager`として責務を再定義する。

#### 2026-09-12「Backend ContextはRender Resourceがborrowする」

Backend Contextの長寿命Ownerを上位に置き、下位がBorrowする原則は維持する。Borrowする具体的Objectが旧Render ResourceからFrontend / Shader / Resource Manager等へ変わるため、旧Class名に依存したContractは読み替える。

#### 2026-09-12「Resource Pipelineはstateless orchestrationとして維持する」

Pipelineが長寿命Stateを持たず、Import Transaction中のTemporary Ownerとなる原則は維持する。一方、**名前をImport Pipelineへ変更しResource Manager下位へ配置、ReleaseをRMへ集約する**ことで、旧PipelineのOperation Scopeを更新する。

#### 2026-10-15「Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする」

FrontendがRenderer全体のOwnerであり、Mesh RendererがStateless Draw Moduleである基本は維持する。一方、**FrontendがRegistryを直接所有し中間Ownerを置かない方針はSuperseded**とする。Frontendは各Resource Managerと各Shaderを所有し、Resource ManagerがRegistry / VBO Managerを所有する。

#### 2026-10-15「Renderer専用ResourceをRenderer Domainへ統合し、Range AllocatorをMemory Domainへ移動する」

RendererのResource Domainを一つにまとめ、CPU / GPUという区別だけでResourceを分割しないDecisionは維持する。今回のImport Pipeline / Resource Managerの配置は、その内部Module構成を明確にする追加の再編である。Range Allocatorは引き続きMemory Domainのlow-level mechanismとする。

#### 2026-10-09「Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する」

Untextured / Textured Materialの区別、Material Value、Vertical Sliceの独立性は維持する。旧Decisionに書かれた「Render ResourceがShaderとRegistryを所有する」という実装前提だけを新Targetに合わせて更新する。TextureのReference Model全体を今回のGeometry / MaterialのRefcount導入と同一視しない。

#### 2026-10-17「すべてのMeshを非共有のRender Modelへ所属させ、Coordinateに描画姿勢のAuthorityを集約する」

MeshのModel所属、Coordinate TransformのAuthority、Resource IDを非所有参照とする判断は維持する。Applicationが参照Resourceをすべて個別に延命する旧判断は、2026-10-18のModel Import Decisionですでに更新されている。今回のResource Manager再編は、そのReference Rightを受け渡す正式な窓口を具体化する。

#### 2026-10-18「Model ImportをResource Dependency解決の入口とし、Model単位のReference LifecycleをRegistry Reference Countingで管理する」

Model ImportによるDependency解決、Model単位の重複排除、RegistryのReference Count、失敗時Rollback、Composite Resource Keyの決定は維持する。**Resource Acquire / Releaseの上位OwnerをRender ResourceからResource Managerに変更し、Reference Countingの実装対象を4種類のGeometryに拡張し、FrontendへのOwner移管をModel Import完成より前に進める**点を更新する。

### Revisit Conditions

- Shader側にVAOを保持したままResource ManagerのVBOをBorrowする方式が、別のRenderer Backendで成立しない、またはVertex Input StateのOwnerを再定義する必要が生じた場合。
- Renderer Backend / Shader / Resource Managerの生成・破棄、GPU Bufferの再生成、Context Loss、Hot Reload等で現行Borrow Lifetime Contractでは不十分となった場合。
- Resource ManagerがDraw・Frame Policy・Shader Stateまで扱い始め、Resource Lifecycle Moduleとしての責務境界が崩れた場合。
- Import Pipelineが実処理をほとんど持たないForwarding Layerになった場合、またはImportが長寿命State / Async Streaming / Residency管理を必要とするようになった場合。
- Geometry / Materialの参照単位がModel単位だけでは表現できない、Runtime差替え・Streaming・跨Domain共有等の具体的要件が生じた場合。
- Resource Managerが保持するRegistry / VBO Managerが大規模化し、Shader別Vertical Sliceの境界より別のLifetime / Ownership Domainが自然と判明した場合。
- Textured MeshやTexture Registryへの参照管理導入で、現在の「Geometry / MaterialはRM、Textureは既存独立Contract」という分担を再評価する必要が生じた場合。

### Related Documents

- `glce_renderer_resource_model_workplan.md` — 本Decisionの具体的移行Work（長期Project管理文書）
- `design_notes.md` — Renderer Resource Domain / Model / Frontend移行の設計メモ
- `glce_near_term_todo.md` — 全体の直近Queue、Renderer / Model Integrationの位置付け
- `validation_policy.md` — 参照更新・Ownership Commit・Cleanup / Fail-stop
- `boundary_model.md` — Registry / RM / FrontendのOwnership・Authority / Borrow関係
- `coding_style.md` — Public / Internal APIと命名・Lifetime・Result Conversion

---

## Decision: VBO ManagerをRenderer Frontendの共通基盤とし、Shader / Resource Managerから引数でBorrowする

**Status:** Partially Superseded（VBO ManagerのFrontend所有は維持、ShaderのVAO構築・VBO Borrowを変更）  
**Update (2026-12-01):** VAO構築に必要なVBOの利用はFrontend側へ移す。ShaderはVBOを必要としない構造へ変更する。VBO Managerの独立したAllocation AuthorityおよびRegistry / Pipelineの必要なOperationでのBorrowは維持する。2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」を参照。  
**Date:** 2026-10-19  
**Scope:** Renderer / VBO Manager / Shader / Resource Manager / Ownership / Borrow / Transitional Migration

### Decision

Renderer Frontendの完成後、**各Mesh種別のVBO Managerの長寿命OwnerをRenderer Frontendとする**。

Renderer Frontendは、対応するResource ManagerおよびShaderも所有する。Resource ManagerとShaderは相互に依存せず、それぞれVBO Managerを必要なOperationの引数で一時Borrowする。

```text
Renderer Frontend [long-lived owner]
│
├── Renderer Backend Context [Owned]
│
├── Untextured Mesh VBO Manager [Owned]
│
├── Untextured Mesh Resource Manager [Owned]
│    ├── Geometry Registry [Owned]
│    ├── Material Registry [Owned]
│    └── Import Pipeline [Stateless / Operation module]
│
└── Untextured Mesh Shader [Owned]
     ├── Shader Program [Owned]
     ├── VAO [Owned]
     └── Uniform Locations / Setters

Resource Manager / Registry  ──(Operation parameter)──> VBO Manager [Borrow]
Shader / VAO initialization ──(Constructor parameter)─> VBO Manager [Borrow]

Untextured Mesh Renderer [Stateless]
    ├── Shader [Borrow]
    └── Resource Manager [Borrow]
```

上図はUntextured Meshの例である。Line / Point / UIも各Vertical Slice固有のVBO ManagerをFrontendが所有する構成を基本とする。**共通基盤とはShaderとResource Managerの双方が利用できる基盤であるという意味であり、全Mesh種別で一つのVBO Manager instanceを共有するという意味ではない。**

Borrowは必要なAPIの引数によって行い、ShaderやResource ManagerのObject fieldにVBO Manager Pointerを恒久的に保存する設計は、今回のTargetでは採用しない。全APIに機械的に渡すのではなく、VBOへアクセスするOperationだけに明示する。

**暫定実装:** Renderer Frontendがまだ存在しないため、現在の`*_render_resource`（将来の`*_resource_manager`）が、対応するVBO Managerを一時的に所有することを許容する。**FrontendがVBO Managerの正式なOwnerとなる段階で、Resource Managerから当該Ownershipを移管する。** この暫定配置を最終Architectureとして固定しない。

Registryは登録ResourceのIdentity、CPU Geometry、VBO Allocation DescriptorとReference CountのAuthorityを持ち続ける。VBO ManagerはGPU Bufferとその内部Allocation操作のAuthorityを持つ。Resource ManagerはAcquire / ReleaseとResource Domainの統括を担当し、Backing Storage全体のOwnerである必要はない。

`vbo_range_t` / `draw_range_t`の定義位置の変更は別Workへ送る。型の移動を本Decisionの導入条件にしない。

### Context — 今回の再検討に至った経緯

2026-10-19の先行Decision「Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する」では、VBO ManagerをResource Managerが所有し、ShaderはVBOをBorrowしてVAOを構築する方針を採用していた。これはShaderがVBOを所有するとRegistryのVBO解放にShaderへの依存が残ること、およびResource ManagerとShaderを分離したいことから導いた構造だった。

API移動・Constructor / Deinitializerの整理を始める中で、Geometry Registryの`deinitialize()`、`unregister()`等がShaderではなくVBO Managerを受け取る方針を検討した。VBO ManagerからRegistryへの依存はなく、RegistryからVBO ManagerへのBorrowで循環Dependencyは生じないことを確認した。このとき、VBO ManagerはRegistryにとってもShaderのVAO構築にとっても必要なResourceである点が改めて明確になった。

その後、VBO Managerの所属を決めるため、ShaderとResource ManagerのOwnership自体を再検討した。

### Discussion History — 検討したOwnership構造

#### 1. ShaderをFrontendが所有する案

Shader Program、VAO、Uniformの管理は描画側の責務であり、Renderer FrontendがShaderのLifetimeを統括する構造は自然である。ShaderをResource Managerから分離すれば、Geometry / Materialの管理DomainがShader Stateを直接所有しなくて済む。

ただし、VAO初期化にはVBO Managerが必要であり、VBO ManagerをResource Managerが所有した場合はShaderがResource Manager側のResourceを参照する。この依存は成立するが、VBO Managerが両者にまたがる立ち位置であることは残る。

#### 2. ShaderもResource Managerへ所有させる案

ShaderとVBO ManagerをResource Manager配下へまとめると、VAO構築に必要なVBOとの関係を同一Ownership Boundary内に閉じられる。既存Render ResourceもShaderとRegistryをまとめていたため、この構成自体が不自然というわけではない。

一方、Resource ManagerはGeometry / MaterialのAcquire / ReleaseとRegistry管理に加え、Shader Program、VAOのLifetimeまで統括することになる。Shader実装を別Moduleへ置いたままでも、Resource Managerの論理責務が拡大する。またShaderだけを再生成する場合の窓口やLifetime ContractもResource Manager側で扱うことになる。

**ShaderをResource Managerへ戻す案を最終採用する理由はない**と判断した。ShaderがResource Managerに所有されなくても、必要なVBOを安全にBorrowできればよい。

#### 3. VBO ManagerをShaderが所有し続ける案

VAOとVBOの使用関係をShader側に閉じられる反面、Registry / Resource ManagerがGeometry Upload / Final Freeを実行するためにShaderへ依存する構造が残る。GPU StorageとShader ProgramのLifetimeも不必要に結びつくため、今回の再編目的に合わない。

#### 4. VBO ManagerをResource Managerが所有する案（直前までの採用案）

Resource ManagerがGeometry RegistryとVBO Managerを所有すれば、Geometry Resourceの取得・解放とそのBacking Storageを同じ管理Domainに収められる。ShaderはResource Managerが保有するVBOを借用してVAOを構築できるため、ShaderからResource Managerへの片方向Dependencyとして成立する。

しかしVBO Managerの役割は、ResourceのUpload / FreeだけでなくShaderのVAO初期化に必要なBuffer Bindにも及ぶ。実際のOperation責務から見ると、VBO ManagerはResource Manager固有の内部部品というより、**ShaderとResource Managerの双方から利用される共通基盤**である。

この認識により、Resource ManagerをVBO Managerの恒久Ownerとする前提を再検討した。

#### 5. VBO ManagerをRenderer Frontendが所有する案（採用）

Renderer FrontendはShaderとResource Managerをともに所有する上位Composition Rootである。VBO Managerも同じFrontendが所有すれば、三者のLifetime関係を上位で保証しつつ、下位では対等な兄弟Moduleが相互に依存せずにVBO Managerを利用できる。

```text
Frontend owns: Backend Context / VBO Manager / Resource Manager / Shader

Resource Manager ─┐
                  ├──> VBO Manager [Operation-scoped Borrow]
Shader           ─┘

Resource Manager ─X─> Shader
Shader           ─X─> Resource Manager
VBO Manager      ─X─> Geometry Registry / Shader
```

これを採用した。

#### 6. Borrow方法としてPointer保持と引数渡しを比較

ShaderとResource Managerの双方がVBO Managerを利用することを理由に、長寿命ObjectへBorrowed Pointerを保存する必要はない。利用が必要となるConstructor / Deinitializer / Import / ReleaseなどのOperationで明示的に引数として渡せば成立する。

このため、**VBO ManagerのBorrowは原則としてOperationの引数で渡し、下位Objectに長期保持しない**ことを採用した。

なお、Shaderが生成したVAOにはOpenGLのBuffer Binding関係が保持され得る。これは`vbo_manager_t*`というC側Object Pointerを保持することとは区別する。VBO Backend ObjectのLifetime / IdentityとVAOとの整合性は引き続き保証が必要である。

#### 7. 直ちにFrontend所有へ移行せず、Resource Managerを暫定Ownerとする案（採用）

議論時点で正式なRenderer Frontendは未完成であり、VBO Managerを最終Ownerへ直接移す場所がない。これを理由にFrontendの実装を拙速に開始したり、既存OwnerからVBO Managerを取り除いたまま所在不明にしたりすることは避ける。

まずResource Manager（移行中は旧名`render_resource`）がVBO Managerを一意に所有し、既存APIの移動、RegistryのShader非依存化、ShaderからVBO操作責務の除去を段階的に進める。Frontendが完成した時点でVBO ManagerのCreate / DestroyおよびOwned FieldをFrontendへ移す。

この際、一時的にResource ManagerとFrontendが同じVBO Managerを二重所有する状態を作らない。移管に伴って必要なConstructor / Cleanup / Validation / Call Site / VAO初期化を同一Workで整合させる。

### Rationale

- **Semantic Ownerに沿った配置:** VBO ManagerはGPU Buffer / Allocationを管理する共通基盤であり、Shader ProgramにもGeometry Registryにも専属ではない。
- **一方向のDependency:** FrontendがOwnerとなり、ShaderとResource Managerは同じVBO Managerだけを必要時に利用する。Shader / Resource Manager間の相互参照が不要になる。
- **最小の長期State:** Operation引数で借りられるVBO Manager Pointerを各ModuleのFieldへ重複保持しない。
- **OwnershipとResource Referenceの分離:** FrontendがVBO Managerを所有しても、個々のGeometryの参照数やFinal ReleaseをFrontendへ移さず、Registry / Resource ManagerのAuthorityを維持できる。
- **Vertical Sliceの維持:** VBO Managerの一般的な役割を共通基盤と捉えながら、各Mesh種別の異なるVertex Format / Buffer Configurationを一つのInstanceへ強制統合しない。
- **安全な段階移行:** Renderer Frontend完成までの暫定Ownerを明示することで、Ownershipが未定の期間や二重Ownerを作らず、作業を小規模なWorkに分割できる。

### Consequences / Implementation Contract

#### 最終OwnershipとDependency

- Renderer FrontendはBackend Context、各Mesh種別のVBO Manager、Resource Manager、ShaderのLifetimeを統括する。
- Resource ManagerはGeometry / Material等のRegistryとResourceのAcquire / Releaseを担う。VBO Managerの長寿命Ownershipを持たない。
- Geometry RegistryはVBO Allocation Descriptorを保持し、個別Resourceの最終解放時に、該当Allocationを発行したVBO Managerを引数でBorrowしてFreeする。RegistryがVBO Managerを所有するわけではない。
- ShaderはProgram / VAO / Uniformを所有し、VAO構築に必要なVBO ManagerをConstructor / Initialization Operationの引数でBorrowする。
- ShaderとResource Managerの間には互いへの直接Dependencyを設けない。Mesh Rendererは描画中だけ両者をBorrowする。
- VBO ManagerのBackend Buffer Identityは、VAOがそのBufferを参照している間に無断で破棄・差し替えない。詳細なRebuild / Hot Reload Policyは将来の検討対象とする。

#### Lifecycle

```text
[Target Create]
  Renderer Backend Context
      ↓
  VBO Manager(s)
      ↓
  Resource Manager(s) / Registry(s)
      ↓
  Shader(s) / VAO(s)  (VBO Managerを一時Borrow)
      ↓
  Frontendを公開

[Target Destroy]
  Shader(s) / VAO(s)
      ↓
  Resource Manager(s) / Registry(s)
      └── RegistryのVBO Allocation解放時にVBO Managerを借用
      ↓
  VBO Manager(s)
      ↓
  Renderer Backend Context
```

Resource ManagerとShaderの相互の厳密な生成順は、FrontendのComplete Constructor / Borrow条件を満たすよう実装時に定義する。ただし、ShaderによるVAO生成より前に対応するVBO Managerが利用可能であり、VBO Managerの破棄より前にそれを参照するVAOおよびAllocationのLifetimeが終わることを保証する。

#### 暫定Ownerの解消条件

- Frontend未実装の間はResource ManagerにVBO ManagerのOwned Field、Create / Destroyが存在してよい。
- Frontend導入時に、対応するVBO ManagerのOwnerをFrontendへ移し、Resource Managerに残るOwned FieldとCreate / Destroyを削除する。
- Resource Manager、Import Pipeline、Geometry Registry、Shaderへは必要なOperation引数で同じVBO Managerを渡す。全APIに機械的に追加するわけではない。
- 途中の移行が完了した時点で、VBO ManagerのOwnerを二重化していないこと、登録済みAllocationの解放元が正しいこと、VAOが有効なVBOを参照することを確認する。
- Reference CountingのAcquire / Releaseがまだ未実装の段階では、既存VBO Write / Free APIを暫定的に公開してよい。Acquire / Release完成後にその公開範囲を再検討する。
- `vbo_range_t` / `draw_range_t`の型所属とHeader移動は独立した後続Taskとし、Ownership移管に混ぜない。

#### 既存のDesign Decisionとの関係

- **2026-10-19「Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する」**: Resource Manager / Shader / Stateless Mesh Renderer / Import Pipelineの責務分離とRegistry Reference CountのAuthorityは維持する。一方、**VBO Managerの恒久OwnerをResource Managerとした部分、およびShader→Resource ManagerのBorrow前提は本Decisionにより置き換える**。旧判断の議論経緯は削除せず、その後の再検討として本Decisionを追記する。
- **2026-10-15「Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする」**: Frontendが上位Ownership / Composition Rootとなる原則は維持する。FrontendがRegistryを直接所有する構成へ戻すのではなく、Resource ManagerがRegistryのOwnerとなる。
- **2026-09-12「Resource Pipelineはstateless orchestrationとして維持する」**: Import Pipelineは引き続きStatelessなOperation Moduleとし、長寿命VBO Manager PointerのOwnerにはしない。

### Revisit Conditions

- ShaderとResource Managerの双方が同じVBO Managerを必要とするという前提が変わり、別のLifetime Domainが自然になった場合。
- VBO ManagerのPer-Slice分離が、実測性能や具体的な跨Slice共有要件を満たせなくなった場合。
- VAO / VBOのRebuild、Backend切替、Context Loss、Hot Reload等により、Operation引数だけのBorrow / Lifetime Contractでは安全性が不足する場合。
- Renderer FrontendのComposition責務が肥大化し、VBO Manager群の専用上位Ownerを設けた方が合理的となった場合。
- GPU Buffer StorageのLifetimeとGeometry Reference Lifecycleが将来のStreaming / Residency管理等によって分離され、現在のRegistry / VBO Manager境界を変更する必要が生じた場合。

### Related Documents

- `glce_renderer_resource_model_workplan.md` — 暫定Resource Manager OwnerからFrontend最終Ownerへの段階的移管
- `design_notes.md` — Renderer Domain / VBO Managerの位置付け
- `validation_policy.md` — Ownership移管、解放とFail-stop
- `boundary_model.md` — Lifetime Authority / Borrow Boundary
- `coding_style.md` — Create / Destroy、Operation Parameter、Public / Internal API

---

## Decision: Renderer Frontendを先行確立し、Untextured Meshの描画経路をFrontendへ直接集約する

**決定日:** 2026-10-20〜21  
**Status:** 採用・Untextured Meshの描画動作を確認済み（2026-10-21時点）。関連Cleanupと追加Validationは未完了。  
**Update (2026-12-01):** FrontendへのDraw集約は維持する。ShaderのProgram / VAO / Uniformという旧責務分担のうちVAOの所有・設定・BindをFrontend側へ移す。2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」を参照。実装は未着手。  
**関連する過去Decision:** 2026-10-15「Renderer FrontendをResource Ownership Rootとし、Mesh RendererをStateless Draw Moduleとする」、2026-10-19「Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する」、2026-10-19「VBO ManagerをRenderer Frontendの共通基盤とし、Shader / Resource Managerから引数でBorrowする」。これらは検討当時の履歴として保持し、本Decisionが**実装方式に関して後から更新した部分**を優先する。

### Context / Background

旧`application_renderer`はBackend Contextと各`*_render_resource`を所有し、Render Resource側ではShader / Registry / Draw / Import・Releaseの操作が集まっていた。Model単位のResource参照権、将来のAcquire / Release、GeometryとShaderの独立したLifetimeを整えるため、Ownership RootとしてのRenderer Frontendが必要だった。

当初は旧Render ResourceをResource Managerへ移す方式や、Frontendと独立したStateless Mesh Rendererを新設する方式を検討した。しかし、Resource Managerの独立責務はReference Counting / Acquire・Releaseの実装前には確定できず、一時的なOwnerを作ってから移管することは二重作業になり得た。また、Draw操作をFrontendから単にMesh RendererへForwardするだけなら、実質的な抽象化が一段増えるだけになる。

そこで、Frontendを先に構築して直接最終Ownerにする方針に変更した。Untextured MeshのSource移行中に、Drawの責務とPublic APIを実際に検討し、独立Mesh Rendererを取り下げた。

### Accepted Decisions

1. **Frontend先行 / Resource Manager導入保留。** `renderer_frontend_t`はRenderer Backend Context、Untextured Mesh用VBO Manager、Geometry Registry、Material Registry、Shaderを直接所有する。`resource_manager`という新Objectを前提にしない。Acquire / ReleaseやModel Pipelineの実装で独立責務が明らかになった場合に改めて検討する。
2. **BorrowをOperationへ限定。** Geometry Pipeline・Geometry Registryの解放処理・ShaderのVAO構築などは、必要なOperationの引数で該当VBO ManagerをBorrowする。ShaderはVBO ManagerやGeometry Registryを所有しない。RegistryもShaderへ依存しない。複数Sliceを一つのVBO Manager Instanceへ強制統合しない。
3. **Untextured MeshのDrawはFrontend Public APIへ直接実装。** `renderer_frontend_untextured_mesh_draw()`がGeometry ID / Material IDからResourceを解決し、ShaderにMaterial・Model Matrixを設定し、VAOをBindして描画する。中間の`untextured_mesh_renderer`専用Moduleや独自Result Domainは作らない。
4. **ShaderはShaderの仕事に限定。** `untextured_mesh_shader`はProgram / VAO / Uniform Operationを担当する。過去の`untextured_mesh_render_resource_draw()`をShader Sourceへ移した暫定実装は不適切であり、Frontend Drawへ移す。Raw OpenGL Draw CallをRenderer Backendへ移す作業は別Trackとする。
5. **Import / Releaseの入口をFrontendへ置く。** Geometry / MaterialのImport / ReleaseはFrontendから既存のStateless Pipelineへ直接委譲し、Pipeline / Registryの責務を再実装しない。Resource IDの取得・解放とRegistry内部のStorage / Transactionを混同しない。現行のImport / Releaseは将来のReference Countingを備えたAcquire / Releaseと同義ではない。
6. **移行では動作優先の局所的な切替を採用。** ApplicationのUntextured Drawは新Frontend経由へ切替済み。旧`application_renderer`と`render_resources`のSourceは、後続のLine / Point / UI移行の参照基準として残す。現時点で無理に削除しない。

### Renderer Updateと個別Setterの再評価

FrontendにView、Projection、Directional Light、Ambient Lightの個別Public Setterを追加したが、描画に必要なUniformを一括更新する`renderer_frontend_untextured_mesh_render_update()`を実装した結果、**Frontend側の個別Setterは不要**と判断して撤去した。Shader Module内の低位SetterはUpdate内部で必要なため維持する。

Updateは対象Shader ProgramをBindしてからProjection / ViewとLighting Uniformを設定する。Directional LightのDirectionはWorld Spaceの方向ベクトルを`w = 0`としてView Matrixで変換し、View SpaceでShaderへ渡す。DrawはGeometry / Material / Model Transformの描画対象ごとの処理を担当する。この分担により、ApplicationはShaderの個々のUniform APIを呼び分けずに済む。

UpdateとDrawにより描画機能が明確になったため、`renderer_frontend_t`の構造体定義を`renderer_frontend_internal.h`に移し、Geometry / Material APIとShader Operationを別Translation Unitへ分割する案も**採用必須とせず保留**した。現時点ではOpaqueなFrontendの内部構造体を`renderer_frontend.c`だけで管理し、今後Line / Point / UIの追加により実際に肥大化・変更干渉が生じたときに再検討する。

### Error / Validation / GPU Boundaryで確認した事項

- `size_t`で保持するDraw RangeをOpenGL `GLint` / `GLsizei`へ変換する前に、各値が`INT32_MAX`以下であることを確認する。`size_t`の加算が必要な箇所では`SIZE_MAX`に基づくOverflow検証を別目的として扱う。Draw Rangeの実際の有効領域検証は、Registry / VBO Managerの既存Contractとの重複に注意して検討する。
- Import Pipelineで`DATA_CORRUPTED`が確定したときは、通常Rollback / Cleanupを続行しない。`untextured_mesh_geometry_pipeline_import_from_file()`ではCleanup冒頭およびVBO Rollback失敗時のEarly ReturnでFail-stopを明示する。これを全Moduleへ機械的に広げること自体は今回のDecisionではない。
- Result Domainを増やすことが目的ではない。Frontendは`renderer_frontend_result_t`を返し、Pipeline / Shader等からのResult Conversionは必要な境界に限る。不要になったConversion・Include・中間Helperは移行が安定した後にAuditする。
- OpenGL State（Program / VAO / Draw、Framebuffer Clear、Depth / Viewport、Swap）の操作順序を区別する。Application側に残るRaw `gl*`操作をFrontend / Backendへ統合するかは、独立したBackend Boundary Cleanupで扱う。

### Current Evidence / Completion Boundary

2026-10-20 23:58のSource Snapshot `glce_source_context(20261020-235854).txt`では、ApplicationがFrontendをCreate / Deinitializeし、Untextured Geometry / MaterialをFrontend APIでImportし、Update / Drawを呼び出している。2026-10-21、ユーザーにより**ペンギンの描画成功（初回の実行で成功）**が報告された。これはRuntime描画の成立を裏付けるが、異常系、Release単体、Canonical Validation、TEST_BUILD・Sanitizerの網羅的完了を意味しない。

次Chatでは描画経路の局所的なBug Auditと不要コード整理を実施する。ただし、旧`application_renderer`と`render_resources`のSourceは保存する。移行完了扱いを旧実装全撤去と同義にしない。Line / Point / UI、Reference Counting、Model Pipeline、Sample Robot End-to-Endは後続Workの対象である。

### Rejected / Deferred Alternatives

- **先にResource ManagerをOwnerとして作る:** 独立責務が未確定で二度のOwnership移管になり得るため、今回の手順では採用しない。
- **専用`untextured_mesh_renderer` ModuleとResult Domain:** Frontend APIとの一対一Forwardingが増え、現行Draw規模で意味のある境界を作らないため採用しない。
- **Frontend側の個別Uniform Setter群を維持:** Render Updateへ集約できるため採用しない。Shader自体のSetterは維持する。
- **Internal Headerを先行新設:** 分割理由がまだ小さく、内部状態の共有範囲を広げるため保留する。
- **旧Renderer / Render Resourceをすぐ削除:** 他Sliceの移植元を失うため保留する。

### Revisit Conditions

- Frontendに複数Sliceを移行した結果、Source分割なしでは責務把握・レビュー・変更が困難になったとき。
- Import / Release / Acquire・Release / Model Pipelineの実装から、独立したStateless Resource OperationまたはStateful Resource Managerが実質的な責務を持つと判明したとき。
- Render Packet / Frame Allocator・複数Shader・Passを導入し、個別DrawとUpdateの適用タイミングが変化したとき。
- Mesh / Model側の構造によってGeometry ID / Material ID / Model Matrixを個別に渡す暫定Draw Signatureを変更すべきとき。

### Related Documents

- `design_notes.md` — Renderer FrontendのCurrent Architectureと保留事項
- `glce_near_term_todo.md` — 直近Cleanupと後続Workの依存順
- `glce_renderer_resource_model_workplan.md` — 長期Migration / Registry Refcount / Model Integration計画
- `validation_policy.md` / `boundary_model.md` — Fail-stop / Ownership / Borrow Contract

---

## Decision: Untextured MeshのVBOとGeometry ResourceのLifecycleをShaderから分離する

**Status:** Partially Superseded（VBO / GeometryのShaderからの分離は維持。VAO所有を変更予定）  
**Update (2026-12-01):** VBO ManagerとGeometry Registryの独立したLifetimeは維持し、VAOもShaderから分離する。Shader破棄はVAO破棄を担わなくなる。2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」を参照。以下は2026-10-21の実装記録。  
**Date:** 2026-10-21  
**Scope:** Renderer / Untextured Mesh / VBO Manager / Geometry Registry / Geometry Pipeline / Resource Lifetime

### Decision

Untextured Meshでは、GPU頂点Bufferの所有、Geometry Resourceの所有、ShaderのGPU State管理を次の責務へ分離する。

```text
Renderer Frontend [Composition / Lifetime Owner]
    ├── VBO Manager [GPU VBO本体とAllocation操作のAuthority]
    ├── Geometry Registry [Resource Name / CPU Geometry / Allocation DescriptorのOwner]
    ├── Material Registry
    └── Untextured Mesh Shader [Shader Program / VAOのOwner]

Geometry Import Pipeline [Stateless]
    CPU Geometry生成 → VBO ManagerへのUpload → Geometry Registryへの登録

Geometry Release
    Registry → VBO Managerから該当AllocationをFree
             → CPU Geometry / Resource Nameを解放
```

VBO Managerを使用する際は必要なOperationの引数でBorrowする。Geometry Registryの`unregister` / `deinitialize`は、Shader Objectを経由せず、渡されたVBO Managerを使用してAllocationを解放する。RegistryはVBO本体を所有しない。

Shaderの責務はShader Program、VAOおよびUniform Operationに限定する。VAOが保持するGPU Buffer Bindingと、Cの`vbo_manager_t*`への長期Borrowは区別する。

### Context

旧Untextured Mesh構造では、ShaderがVBOを所有・操作することを前提とした説明やAPI関係が残っていた。これではGeometry Resourceの解放がShaderのLifetimeやInterfaceに結び付き、Shader、Geometry Registry、GPU Storageの責務を独立に扱いにくい。

2026-10-19の「VBO ManagerをRenderer Frontendの共通基盤とし、Shader / Resource Managerから引数でBorrowする」と、2026-10-20〜21の「Renderer Frontendを先行確立し、Untextured Meshの描画経路をFrontendへ直接集約する」で最終OwnerとDependency Directionは決定済みだった。本Decisionはそれらを改めて置き換えるものではなく、Untextured Meshへ適用した結果を具体的なResource Lifecycleとして確定する。

### Rationale

- GPU StorageのAuthorityをShader Program / VAOのAuthorityから分離できる。
- Geometry Registryは自身が所有するAllocation Descriptorを基に、Shaderに依存せず登録済みGeometryを解放できる。
- Import Pipelineを一時的な構築・転送・登録Transactionのまま維持できる。
- Frontendが各ObjectのLifetimeを一元管理しながら、Registry内部のResource Identityや解放処理まで所有する必要がない。
- Source内のOwnership説明、Release API Contract、コメントを同じLifecycleに一致させられる。

### Consequences / Implementation Contract

- Shaderの破棄はShader ProgramとVAOを解放する。登録済みGeometryのCPU ResourceやVBO AllocationはShaderの破棄責務ではない。
- Geometry RegistryはResource Name、CPU Geometry、VBO Allocation Descriptorを管理し、登録済みResourceの解放を調整する。VBOそのもののOwnerにはならない。
- Geometry PipelineはVBO ManagerへのWriteを行い、Registry登録成功後の長期Resource Ownershipを保持しない。
- Registryの`deinitialize`は登録済みEntryの終了処理とLogical Lifetimeの終了を担当するが、Subsystem Allocatorから得たRegistry本体・Entry配列のBacking Storageを個別にFreeするものではない。
- VBO ManagerおよびBackend Contextの破棄は、それらを使用するShader / Registry等の終了後とする。
- 既存Doxygen / コメントについては旧Shader-owned VBOや旧Release順序を前提とする記述を整合させる。これは既存Contractの修正であり、新しいDocumentation Policyの導入ではない。
- Geometry / MaterialのReference CountingおよびAcquire / Releaseは未実装の後続Workとし、今回の`unregister`をReference Count付きの最終Releaseと同一視しない。

### Related Decisions / Revisit Conditions

2026-10-19のVBO Manager共通基盤Decisionと、2026-10-20〜21のFrontend先行Decisionを優先して参照する。VBOの再生成、VAOのBuffer Binding更新、Context Loss、Streaming / Residencyなどで現在のLifetime関係を維持できなくなった場合は再検討する。

### Related Documents

- `design_notes.md`
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`

---

## Decision: Untextured Mesh ShaderのBackend ContextはOperation単位でBorrowし、長期保持しない

**Status:** Accepted（Untextured Mesh Shaderに実装済み。他のShaderには未展開）  
**Update (2026-12-01):** Backend ContextのOperation単位Borrow原則は維持する。VAO関連OperationはFrontend側へ移管するため、ShaderがVAOを管理する記述は変更前の履歴とする。2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」を参照。  
**Date:** 2026-10-21  
**Scope:** Renderer / Shader / Backend Context / Borrow / API Boundary

### Decision

`untextured_mesh_shader_t`は`renderer_backend_context_t*`を内部Fieldとして保持しない。

Shader Program / VAOの生成、破棄、Bind、Uniform設定など、Backend Contextを必要とするAPIは、実行するOperationの引数としてBackend ContextをBorrowする。Private Helperも必要な場合に引数を受け取り、長寿命ObjectへPointerを保存しない。

Backend ContextのOwnerはRenderer Frontendのままとし、ShaderがContextを生成・破棄したりOwnershipを取得したりすることはない。

```text
Renderer Frontend
    ├── Backend Context [Owned / unique within current GLCE Renderer]
    └── Untextured Mesh Shader [Owned]
            └── Shader Program / VAO [Owned]

Renderer Frontend Operation
    └── Untextured Mesh Shader API
            ├── Shader Resource [Borrow]
            └── Backend Context [Operation-scoped Borrow]
```

### Context / 旧Decisionの位置付け

2026-09-12の「Backend ContextはRender Resourceがborrowする」では、各Render ResourceのConstructorでBackend Contextへの長期依存を確立し、各OperationでContextを渡し直さない構造を採用した。

この判断には、Backend Contextを上位で一元所有することに加え、CallerへBackend Contextを意識させず、Render Resource単位でAPIを完結させる狙いがあった。当時はRenderer Frontendが現在のようにShaderとBackend Contextを直接所有・統括する構造ではなかったため、長期Borrowは合理的だった。

その後、Renderer FrontendがBackend ContextとUntextured Mesh Shaderをともに所有し、ApplicationにはFrontendの高位APIだけを公開する構造が成立した。Frontend内部で必要なContextをShader Operationへ渡しても、Application側へBackend Contextを露出させずに済む。

また、VBO ManagerはすでにVAO初期化等のOperationで引数Borrowする方式を採用している。Backend Contextについても、Shader Object自身に非所有Pointerを保持する必要性を再評価した。

### Rationale

- Backend Contextへの依存が、Shader Objectの隠れた長期Fieldではなく、実際にBackendを使用するOperationの引数として明示される。
- Contextを渡す責務はRenderer Frontend内部に閉じるため、Application向けFrontend APIの抽象化境界は変わらない。
- Shaderの長寿命StateをShader Program / VAO / Uniform関連情報へ限定できる。
- Frontendが唯一のBackend Contextを所有・管理する現在のGLCEでは、異なるContextのIdentityを照合する仕組みを今回新設する必要はない。
- VBO ManagerのOperation-scoped Borrowと同じLifecycleの考え方で下位Resourceを扱える。

### Rejected / Superseded Alternatives

- **ShaderがBackend Contextへの長期Borrow PointerをFieldとして保持する:** 旧Render Resource境界を前提としたAPI簡素化の利点はあったが、現在はFrontendからOperation引数として渡せるため採用しない。
- **各ShaderがBackend Contextを所有する:** Backend ContextはSystem-level Resourceであり、ShaderごとのOwnerへ分散させない。
- **Global SingletonをShader内部から暗黙参照する:** OperationのDependencyがAPIから見えなくなるため採用しない。
- **複数Backend Contextを取り違えた際のIdentity照合を追加する:** 現行GLCEは唯一のBackend Contextを扱う設計であり、今回の変更の要件とはしない。

### Consequences / Implementation Contract

- `untextured_mesh_shader_create()`では従来どおりBackend Contextを受け取り、初期化時にのみ使用する。作成後のShader Instanceには保存しない。
- `destroy`、`use`、`vao_bind`、Matrix / Lighting / Material Uniform Setterは、必要なBackend Contextを引数で受け取る。
- Renderer Frontendは生成、通常破棄、Constructor失敗時のRollback、Render Update、Drawの各経路から同じOwned Contextを渡す。
- Shaderが利用するBackend Contextは、Shader Program / VAOの生成から破棄まで有効である必要がある。Renderer FrontendはShaderの終了後にContextを終了させる。
- この変更はObject Ownershipそのものを変更するのではなく、**長期BorrowをOperation-scoped Borrowへ変更する**ものである。
- `line_mesh_shader`、`point_mesh_shader`、`ui_mesh_shader`の同種変更は未実施であり、後続のSlice移行時にそれぞれの実装・API Contractと併せて検討・適用する。Untexturedの完了をもって全Shaderが対応済みとは扱わない。
- Backend Contextの一意性という現行前提が将来変わった場合は、その時点で適切なIdentity / Capability Contractを別途検討する。

### Supersession / Related Decisions

2026-09-12の「Backend ContextはRender Resourceがborrowする」は**上位によるContext所有と下位非所有Borrowの原則を維持する**。一方、Untextured Mesh Shaderに対する「生成時にContextへの長期依存を固定し、各Operationでは渡し直さない」という部分は、本Decisionにより更新する。旧Decisionの検討経緯はそのまま残す。

2026-10-20〜21の「Renderer Frontendを先行確立し、Untextured Meshの描画経路をFrontendへ直接集約する」と併せて適用する。

### Related Documents

- `design_notes.md`
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `boundary_model.md`

---

## Decision: Untextured ModelのEnd-to-End完成を他Mesh Sliceへの横展開より優先する

**Status:** Accepted（作業順序の決定。Model End-to-Endの実装完了ではない）  
**Date:** 2026-10-21  
**Scope:** Renderer Migration / Model Lifecycle / Resource Acquire・Release / Work Sequencing

### Decision

Untextured MeshのFrontend単独描画が成立した後、ただちにLine / Point / UIのFrontend移行へ進まず、**Untextured ModelのResource Lifecycleと描画経路を縦方向にEnd-to-Endで完成**させる。

直近のUntextured Frontend Cleanupが完了した後の作業順序は次のとおりとする。

```text
Untextured FrontendのBug Audit / Cleanup / 検証
    ↓
Untextured Geometry Registry Reference Counting
    ↓
Untextured Material Registry Reference Counting
    ↓
Untextured Geometry / Material Acquire・Release
    ↓
Untextured Model Config / Model Pipeline
    ↓
Sample Robot End-to-End / Sharing / Rollback
    ↓
実装結果に基づくRenderer / Model / Resource Boundary Review
    ↓
Line / Point / UIをSliceごとに移行
```

既存Work Planの識別子では、`C1–C3 → W6 → W7 → W8 → W9 → W10 → W5 → W4`の順である。W番号は履歴参照のため再採番しない。

### Context

Untextured MeshのFrontend経由の正常描画は、Backend Context / VBO Manager / Registry / ShaderのOwnershipと描画連携を一定程度確認できる。しかしModelを導入したときに必要な、ResourceのCache Hit / Miss、Reference Count、Model単位のReference Right、複数Modelでの共有、Coordinate Tree、Posture、失敗時Rollbackまで成立したことは意味しない。

ここでLine / Point / UIへ同じOwnership形状だけを先に複製すると、Untextured Modelの実装で新たに判明したResource Boundaryの変更を、複数Sliceへ再適用する可能性がある。

### Rationale

- 一つのVertical SliceでImportからModel単位の最終Releaseまで検証してから、他Sliceへ設計を展開できる。
- Reference Counting、Acquire / Release、Model PipelineとのDependencyが実装によって具体化するため、Resource Managerを先行して固定する必要がない。
- 複数Sliceへ広げた後の大規模なAPI / Ownership再変更を抑えられる。
- 各Slice固有のGPU StateやTexture Lifecycleを、未確認の共通化へ強制せずに済む。
- Sample Robotを使い、複数Geometry、階層Transform、Resource Sharing、Rollbackという実際の利用形態で検証できる。

### Rejected Alternative

Untexturedの単独Drawが成功した時点でLine / Point / UIを一括してFrontendへ横展開し、その後で全SliceのReference Counting / Model連携を追加する方式は採用しない。初期段階の描画成功だけではModel境界の設計を十分に検証できず、同じ変更が複数Sliceへ波及するためである。

### Consequences / Completion Boundary

- `W6`および`W7`はまずUntextured Geometry / Material Registryを対象とする。他3種類のGeometry RegistryのReference Countingは、それぞれのSliceを移行する`W4`で必要に応じて扱う。
- `W8`ではResource Managerの新設を必須としない。実際に必要なAcquire / Release境界から、Frontend内Operation、Stateless Module、独立Resource Manager等を比較する。
- `W9`のModel PipelineではFrontendへの循環依存を作らず、Modelが取得・保持するResource Reference Rightを明示する。
- `W10`では同一Model内の重複Acquire抑制、複数Modelの共有、一方だけのRelease、最後のRelease、Posture反映、失敗時Rollbackを検証する。
- `W5`のArchitecture Reviewは、Model利用実績が得られた後に行う。
- `W4`でLine / Point / UIを一種類ずつ移行する際、ShaderのBackend Context長期Borrow廃止を含むUntexturedで得た知見を適用対象として確認する。
- 旧`application_renderer`と`render_resources`のSourceは、後続Sliceの移植元として当面保持する。Untextured Modelの完成とLegacy Sourceの全撤去を同義にしない。
- 最新の進捗、未完了項目、詳細Done条件はWork PlanとNear Term TODOを正本とし、このDecisionでは採用した**順序と理由**を固定する。

### Revisit Conditions

- Untextured Modelを完成させる前に他Sliceの移行が必要となる、具体的で優先度の高い要件が生じた場合。
- Model Pipelineの実装から、他Sliceの共通基盤を先に導入した方が依存関係や検証を明確に改善できることが判明した場合。

### Related Documents

- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `design_notes.md`

---

## Decision: Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する

**Status:** Partially Superseded（Mesh / Coordinate Index対応・Tree所有は維持。共有不変Modelの必須化は2026-10-27 Decisionで変更）  
**Update (2026-10-27):** 2026-10-27の正常系ではModelがCoordinate Treeを持ち、Mesh Indexから対応World Matrixを計算して描画する。共有不変Definition / Instance分離は必須化せず、後日の具体的需要から再検討する。  
**Update (2026-10-28):** その後、共有Resource参照と個体別Treeの分離が動作確認され、`render_model_t`がCoordinate Bindingを保持することも再評価した。Resource参照の集合を`model_resource_map_t`、組立構造とCoordinate Bindingを`model_assembly_config_t`に分離する新Decisionを優先する。ここに記載した旧Field配置・型名は当時の設計経緯として保持する。
**Update (2026-10-30):** 共有Runtime定義としてのResource Mapは初期Transform Treeと型別Mesh–Coordinate Bindingを所有し、Robot個体はTreeをDeep Cloneする構造を採用。旧`render_model_t`を共有不変Definitionとする設計とは同一ではないため、現行の責務・型名は2026-10-30 Decisionを正本とする。  
**Date:** 2026-10-24  
**Scope:** Render Model / Mesh / Coordinate Tree / Resource Reference Right / Ownership / Model Configuration / Instance Sharing

### Decision

1. **`render_model_t`は、描画インスタンスごとの可変Objectではなく、同一構成の複数描画個体から共有できる描画設計情報を表す。** Meshの種類・構成、MeshとCoordinateの対応、Coordinate Hierarchyおよび設計上の固定Transformは共有Modelに属する。`render_model_t`はOpaque Typeとし、具体的なStorageや可変Pointerを公開しない。共有Modelはロボット固有の型や関節の意味を知らない。
2. **`xxx_mesh_t`はGeometry / Material / Texture等のResource IDと、Mesh種別固有の描画属性を保持するValue Typeとする。Coordinate IDは保持しない。** Mesh自身はLocal / World / Model Matrix、個体姿勢、可変Visibilityを所有しない。Geometry等のResource実体は引き続きRegistryが所有する。
3. **MeshとCoordinate IDの対応は`render_model_t`内部で管理する。** 種別ごとの`xxx_mesh_t[]`と`coordinate_id[]`を同一Indexで対応付け、共通のMesh Countを使用する。別個の`binding_t`やMesh–Coordinate Binding Collection型を現段階では設けない。これは二つの独立Collectionではなく、一つのModel-ownedな論理的対応関係である。配列の長さ・Index対応・Coordinate参照の有効性はModelの内部Invariantとする。具体的なMemory Layoutは公開Contractとしない。
4. **`model_transform_tree_t`の既存Pointer-based Tree表現を当面維持する。** Parent / Childの構造、各Coordinateの設計上のLocal Translation / Rotationは共有Modelの固定構成を表す。Meshを持たないCoordinate、複数Meshが参照するCoordinate、Meshを持たないModelも引き続き許す。
5. **完成した共有Modelの構成およびDefault Transformは変更禁止とする。** Model Import / Construction中は必要なTree構築・初期化を行えるが、成功したModelのLifetimeでは、Mesh構成、Coordinate Binding、Hierarchy、固定Translation / Rotationを更新しない。既存の`model_transform_tree_rotation_set()` / `model_transform_tree_translate_set()`等のMutation APIは、全体のEnd-to-End成立を確認した後、構築用途との切り分けを行って不要な公開経路を削除する。それまでは旧APIがSourceに存在しても、完成済みModelに対して使用しない。
6. **Modelが使用するResourceのReference Rightは、共有ModelのLifetime単位で保持・返却する。** 同一Model内では同一Registry Resourceにつき一参照だけをAcquireし、Model Releaseで当該Modelが保持する参照集合を返却する。複数の描画個体が同一`render_model_t`をBorrowしても、その個体数に応じてRegistry Countを増減させない。別個にImportされた共有Model Object同士が同一Resourceを使用する場合は、各Modelがそれぞれの参照権を持つ。Model自身はRegistry Countを操作・判定しない。ModelをBorrow中の個体／Render Packetが存在する間のModel Lifetimeは、その利用関係を管理するApplicationが保証する。
7. **個体ごとの姿勢・配置・表示状態を共有Modelへ格納しない。** それらのOwnerは利用側とし、まずApplication側の機種固有Model / `robot_type_current_posture_t`等で管理する。用途横断の`render_model_instance_t`や`render_model_definition_t`を今回新設しない。
8. `render_model_config_t`は共有Modelの構築入力として維持する。Coordinate Configに記載するTranslation / Rotationは設計上の固定Transformであり、個体ごとの現在姿勢やWorld配置ではない。旧`render_model_create()`に存在する個体配置を想定したRoot Translation / Rotation引数は、新しいImport / Construction Contractに合わせて再設計する。

### Context / Change Reason

2026-10-17のDecisionでは、各`render_model_t`が一つの描画インスタンスに対応し、各MeshがCoordinate IDを直接持ち、Modelが個体ごとのCoordinate TreeとVisibilityを管理する構成を採用した。当時はMeshとCoordinateの関連付けを一か所へ集約し、別Binding型を増やさず、個体ごとの状態共有を避ける合理性があった。

その後、Render PacketをModelとFrontendの境界に置く設計を再検討し、Mesh自体を描画Resource参照、ModelをMeshとCoordinateの対応を持つ構造、Packetを解決済みDraw情報へ分けることが明確になった。さらに、同じ機種の複数個体ではMesh構成、Coordinateの接続関係、取付位置・固定回転がすべて共通であり、異なるのは主に現在姿勢やWorld配置であることを確認した。設計情報まで個体数に応じて複製する必要はない。

固定Translation / Rotationもロボットの設計情報である。したがって、既存TreeからTransformをすべて分離する必要はない。Treeを共有Model内に残し、各個体のPostureを利用側で合成する方が変更範囲とConcept数を抑えられる。

また、`binding_t`と独立したCoordinate ID配列は、現段階では同一のIndex対応を異なる物理Representationで表現するものに過ぎない。OpaqueなModelが対応Invariantを保証できるため、追加のBinding Typeを設けない。

### Rationale

- 共有可能な設計情報と個体ごとに変化する状態のAuthorityが一致する。
- ModelをOpaque化することで、Mesh配列・Coordinate ID配列の対応関係と構築後の不変条件を境界内に閉じられる。
- MeshをResource参照Value Typeとして保ち、Coordinate IDというModel-local Identityへの依存を除ける。
- 既存`model_transform_tree`の親子構造・固定Transform表現を再利用でき、Tree Storageの全面再設計を先行しなくて済む。
- Registryの共有・Reference Countingを維持しながら、同一Modelを使う個体数に比例したAcquire / Releaseを不要にできる。
- `render_model_definition_t` / `render_model_instance_t` / `binding_t`を必要性なく増やさない。

### Considered / Rejected Alternatives

- **描画個体ごとに`render_model_t`を構築する:** 各個体の姿勢を独立管理できるが、同一のMesh / Coordinate構成を重複保持するため不採用。
- **DefinitionとInstanceの二層をEngineへ導入する:** 一般的なInstancing管理には適するが、現時点の個体姿勢はApplication固有の型で表現でき、汎用Instance Objectを新設する要件がないため見送る。
- **Coordinate TreeからすべてのTranslation / Rotationを分離する:** 固定取付Transformまで個体状態として扱う必要はなく、既存Treeの有効な設計情報表現を失うため採用しない。
- **`xxx_mesh_t`へCoordinate IDを格納する:** Model-localな空間Identityが、Resource参照を表すValue Typeと混在するため採用しない。
- **`binding_t`配列を新設する:** MeshとCoordinate IDのIndex対応をModel内部Invariantにできるため、専用型の追加を現時点では見送る。
- **描画個体ごとにRegistry Reference Rightを保持する:** Resourceの実体は共有Modelに依存しており、個体数による重複したRegistry Count管理を避ける。

### Consequences / Implementation Contract

- 現行`render_model.h`は非OpaqueなFieldを公開しており、まだ本Decisionの形ではない。Opaque Typeへの変更と、各Mesh種別の読取API / Count API / Coordinate参照APIの整理が必要。
- Model PipelineはConfigから共有Modelを構築し、必要ResourceをAcquire、権利集合をModelへCommitする。失敗時は取得済み参照をRollbackし、`DATA_CORRUPTED`確定後の通常Cleanupは行わない。
- Model Releaseは一つの共有Model ObjectのLifecycle終了であり、各描画個体の終了ではない。参照集合をConfigの再走査なしで返却する。
- `render_model_t`をBorrow中のApplication ObjectやFrame Packetが存在する間にModelを破棄しない。PacketがResource参照を独自所有する方式への変更は本Decisionに含まない。
- 完成済みModelを可変にするGetterやTree PointerのMutating Borrowは提供しない。Treeの構築専用操作は必要な期間に限って利用し、完成後Mutation APIを削除する際にはConstructionが引き続き成立することを確認する。
- Meshの可変Visibilityは個体側に移す方向とし、Applicationでの識別・Filteringの具体APIはSample Robot / Packet Integrationで決定する。
- 一時的なLine / Point、静的構造物、他の機械にも同じ共有Modelを利用できる。ただし各用途の姿勢・表示状態表現を汎用化する判断ではない。

### Supersession / Related Decisions

- **2026-10-17「すべてのMeshを非共有のRender Modelへ所属させ、Coordinateに描画姿勢のAuthorityを集約する」:** 「Modelごとに独立した個体状態を持つ」「MeshがCoordinate IDを保持する」「ModelがRuntime Visibility / 姿勢を持つ」の部分を本Decisionで更新する。Treeの空Node、ModelがMesh構成を管理すること、Resource実体をRegistryが所有することは維持する。
- **2026-10-18「Model ImportをResource Dependency解決の入口とし、Model単位のReference LifecycleをRegistry Reference Countingで管理する」:** Model単位のReference Right、Resource重複排除、Transaction、Registry Count Authorityは維持する。「Modelを複数Importして描画個体を増やす」という利用想定を、**一度Importした共有Modelを複数個体がBorrowする**方向へ変更する。別途ImportされたModel同士は独立した参照権を持つ。
- **2026-10-18「Render Model Configを独立Moduleに集約し、具体的なInitialize APIを設ける」:** Config独立、Owned String / Initialize、Subdirectory方針は維持する。
- **2026-10-21「Untextured ModelのEnd-to-End完成を他Mesh Sliceへの横展開より優先する」:** 縦方向優先は維持する。End-to-Endの共有検証は複数Model生成だけでなく、単一共有Model＋複数個体の描画を含める。

### Revisit Conditions

- 個体ごとにMesh構成やHierarchyを改変する具体的要件が生じた場合。
- 大量Instancing、Model Definitionの同一性Cache、Shared Model自身の参照カウント等が必要になった場合。
- Shared ModelのLifetime管理をApplication側Borrow Contractだけで安全に維持できなくなった場合。
- Model内のMesh / Coordinate ID配列の同期管理やData Localityに実際の問題が生じた場合。

### Related Documents

- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `design_notes.md`

---

## Decision: 個体姿勢から描画Matrixへの変換はApplication固有Moduleが担当し、Render PacketをFrontendの入力境界とする

**Status:** Partially Superseded（機種固有PostureのApplication所有を維持。汎用Matrix取得とFrontend Draw入力は2026-10-27 Decisionで更新）  
**Update (2026-11-13):** このDecisionで未実装としていたRender Packetは、現在Sample Robot Sceneで所有・構築・Drawへの入力として利用されている。機種固有PostureをApplication側のModel Moduleが解釈し、Renderer FrontendへRobot固有Semanticsを持ち込まない原則は維持する。旧記述の「ApplicationがPacketを構築」はApplication Layer内のSceneが担当する形へ具体化した。

**Update (2026-10-27):** 汎用的な階層World Matrixは現在のRender Model Getterが計算し、Renderer FrontendはMeshとMatrixを直接受け取る。Robot固有の関節の意味はApplicationに維持する。Render Packetは未実装の将来候補であり、現行描画の必須Interfaceではない。
**Date:** 2026-10-24  
**Scope:** Application Model / Posture / Model Transform Tree / Render Packet / Renderer Frontend / Future Render Pass

### Decision

1. **個体ごとの現在姿勢はApplication Domainが所有する。** Sample Robotでは`robot_type_current_posture_t`相当の機種固有型を使用し、関節の意味、回転軸、姿勢制約、現在位置等をRenderer共通の`render_model_t`に持ち込まない。個体全体のWorld配置をどのApplication Stateへ含めるかは具体的なRobot API設計で決める。
2. **Postureから描画用World / Model Matrixを算出するOperationは、各機種固有のApplication Moduleに属する。** 同Moduleは共有Modelが持つ設計上のCoordinate Treeを参照し、対象CoordinateからRootまでの各階層でDefault Local Transformと当該個体のPosture Transformを合成する。完成済みTree自身のTranslation / Rotationは変更しない。汎用的な行列演算にはEngineのMath Utilityを利用できる。
3. **Coordinate Treeへ、設計上のDefault Local MatrixとParent関係を読み取るAPIを追加する方向とする。** 既存`model_transform_tree_world_matrix_get()`で得られる設計上のWorld Matrixに対象Nodeの姿勢だけを後掛けする方式では、途中の関節が子孫へ与える影響を表現できない。必要なGetterの正確なName、Root表現、出力形式、`render_model_t`からTree情報を安全に公開する境界は実装段階で決める。`render_model_t`のOpaque性を破って内部Treeを可変Pointerとして返さない。
4. **Applicationは共有Modelと個体姿勢からFrame用のRender Packetを構築し、Renderer Frontendへ渡す。** Render Packet Module / Value TypeはEngine側に配置する。Applicationは描画対象の選択、個体の姿勢反映、Visibilityによる取捨選択、将来のRender Pass構成のPolicyを所有する。共通のPacket格納操作やStateless HelperをEngine側へ置くことは妨げない。
5. **Render PacketはMesh / Shader種別ごとにCountと連続したDraw Entry群を持つ方向とする。** 各Draw Entryには描画Resource参照と、個体姿勢を反映して解決済みのModel Matrixを対応付ける。FrontendはPacketを受けてDrawを実行し、Application固有のPosture型、共有ModelのCoordinate Tree、関節の意味を解釈しない。Entryの具体的な型、Mesh ValueのCopy / Borrow、MatrixのInline保持 / 別配列、Packet Capacity等は実装時に決める。
6. **Render PacketとRender Passは別概念とする。** 将来のRender Passの組立て、描画対象の割当てと順序に関するApplication Policyを維持し、FrontendがModel Arrayから独自にPassを推定・構築する方式を通常の入口としない。Pass / Sorting / Culling / Frame Allocatorの最終Data Modelは今回は確定しない。
7. **PacketはFrame内のBorrowed Resource参照を基本とし、描画個体ごと・FrameごとのRegistry Acquire / Releaseを行わない。** Packetが使用するResourceと共有ModelはそのPacketの利用終了まで有効でなければならない。具体的なPacket StorageのOwner、Reset / Capacity / Failure ContractはPacket実装時に決める。

### Context / Change Reason

Model Arrayを直接Renderer Frontendへ渡す方式でも描画自体は成立する。しかしFrontendがModelを走査し、Coordinate / 個体姿勢を解釈し、Meshを分類する責務を持ち始める。さらに将来Render PassをApplicationが組み立てる場合、Model内のどのDrawをどのPassへ含めるかをFrontendへ委譲するか、別途Filter機構を追加する必要がある。

一方、共有Modelと個体姿勢を分離すれば、個体ごとの描画MatrixはModel単独では決定できない。機種固有PostureからCoordinateごとの変換を定める知識はApplicationにあり、Frontendへ持ち込むべきではない。そこでRender Packetを明示的な描画情報境界とする。

### Rationale

- Applicationの機種固有Semanticsと、RendererのDraw実行を分離できる。
- Coordinate Treeの設計上の固定Transformを保持したまま、個体ごとの階層姿勢を正しく合成できる。
- 複数個体・複数ModelのDraw情報をShader別に集約でき、FrontendをModel内部Representationから独立させられる。
- 将来のPass構築においてApplicationが描画対象・順序を決めるAuthorityを維持できる。
- Render PacketをEngine側の汎用Valueとして提供しつつ、Application固有の処理を適切なVertical Sliceへ閉じられる。

### Considered / Rejected Alternatives

- **Model ArrayをFrontendへ直接渡し、Frontendがすべての描画要求を導出する:** 現時点の描画は可能だが、Model解釈と将来のPass構築Policyの境界が曖昧になるため、通常経路には採用しない。
- **Engine側の汎用Model Instanceへ姿勢を保持する:** 各機種のPostureの意味が異なり、新しい汎用Instance型を作る必要がないため見送る。
- **描画直前に共有TreeのTransformを個体姿勢で書き換える:** 他個体と共有する固定設計情報の不変性を壊すため採用しない。
- **設計上のWorld Matrixだけを取得して対象MeshのPostureを後掛けする:** 中間関節の姿勢が子孫に伝播せず、階層動作を一般には表現できないため採用しない。
- **最初からRender Pass / Frame Allocator / Sortingを一般化する:** まずUntextured Packetの実動作でOperationとLifetimeを確立し、具体的要件を得てから拡張する。

### Consequences / Integration Contract

- 新しいRender ModelのGetterは、前に検討した「Mesh + 個体ごとの最終Model Matrix」をModel単独で返すContractにはしない。ModelはMesh + 所属Coordinate ID等の設計情報を読み取り可能にし、ApplicationのRobot Moduleが姿勢反映済みMatrixへ変換する。
- 共有TreeのDefault Local Matrix / Parent取得に必要なAPIを整備する。姿勢反映時の基本形は、親World Matrixと当該NodeのFixed Local Matrix、機種固有Posture Matrixを階層ごとに合成すること。典型的には`W_child = W_parent * D_child * P_child`だが、回転中心・座標Conventionに応じた詳細Semanticsは各Application Moduleで定める。
- Root全体の配置Matrixは、Application側で個体位置を解決して必要箇所へ合成する。固定Tree側のRoot Transformを個体ごとに書き換えない。
- Packet生成中のModel / Registry ResourceのBorrow Lifetime、PacketのFrame終了、Frontend Draw完了、Shared Model Releaseの順序を明示したContractにする。Model Release時はそのModelを使用するPacketが残っていないことをApplicationが保証する。
- Render PacketはまずUntextured MeshのEnd-to-Endで検証し、Line / Point / UI用Collectionは各Slice移行時に具体化する。高度なRender Pass / Sortingは後続Workとする。
- Sample Robotの検証では、同一共有Modelを参照する複数の異なるPostureから異なるMatrixを生成し、一方の個体状態変更が共有Modelや他個体に影響しないことを確認する。

### Supersession / Related Decisions

- **2026-10-16「Render PacketをShader別Draw Collectionとし、Model連携を先に検証してからOrchestrationを抽出する」:** Shader別Collection、Tree順序とDraw順序の分離は維持し、**Untextured Model End-to-Endに最小Packetを組み込む**形にWork順序を更新する。後続R4はRender Pass / Frame Allocator等の拡張を扱う。
- **2026-10-17「Application固有Modelが姿勢と診断描画の意味を管理し、Render Modelを汎用描画構成に限定する」:** 機種固有PostureのAuthorityは維持する。Postureを可変なRender ModelへApplyする想定を、**共有Model + 個体PostureからPacketを生成する方式**へ更新する。
- **2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」:** 本Decisionは共有ModelとApplication個体状態の間の変換Boundaryを確定する。

### Revisit Conditions

- GenericなAnimation / Skeleton / SimulationがApplication固有Moduleから独立したTransform Authorityを必要とする場合。
- PacketのCopy / Borrow CostやFrame Allocation、Pass間共有に具体的な性能・Lifetime問題が生じた場合。
- FrontendへScene / Model Arrayを直接渡す具体的用途が、Packet方式より明確な価値を示した場合。

### Related Documents

- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `design_notes.md`

---

## Decision: 共有描画設計情報を`render_model_definition_t`と呼び、Model RegistryをIdentity / Ownership / const Borrowの境界とする

**Status:** Superseded（2026-10-25 Decisionで改名・Model Registry案を撤回。2026-10-27にEngine外配置のTargetを追加）  
**Update (2026-10-27):** このDecisionの`render_model_definition_t`改名・Model Registry設置は2026-10-25のDecisionですでに撤回済み。共有不変Modelの必須化も2026-10-27に見直した。過去の検討経緯として本文を保持する。
**Date:** 2026-10-24  
**Scope:** Renderer / Render Model Definition / Model Registry / Immutability / Identity / Reference Lifetime / Application Borrow

### Decision

1. **従来の`render_model_t`を`render_model_definition_t`へ改名する。** この型は、各描画個体の現在状態を表すModel Instanceではなく、描画に必要な共有可能な**設計情報（Definition）**を表す。従来の`render_model_t`が持っていた個体姿勢・位置を想起させる曖昧さを解消する。`render_model_definition_t`はOpaque Typeとし、構築成功後は不変とする。
2. **Model Definition Registryを新設する。** RegistryはDefinitionの登録Identity、完成済みObjectの実体Ownership、取得・参照・解放のLifecycleを管理する。ApplicationはModel Objectの可変Pointerやその内部配列を所有・直接変更せず、Registryを通して利用する。
3. **Registryの読み取りAPIでは`const render_model_definition_t *`をBorrowさせる。** `const`は利用側からのMutationを防ぐAPI上の意思表示であり、Objectの絶対的な不変性・生存保証そのものではない。不変性はOpaque境界、構築完了後のMutation経路封鎖、Ownerが保持するInvariantによって保証する。借用期間中はDefinitionと依存Resourceが生存していなければならない。
4. **Model Definitionが必要とするGeometry / Material等のReference Rightは、Registryに登録された当該DefinitionのLifetimeに結び付ける。** RegistryはDefinitionを最終的に取り除く際に、Definitionが取得したユニークなReference Rightの返却を調整する。Reference Rightの実体をDefinition内部の集合とするか、Registry Entryに属させるかは実装時に詳細化する。いずれの場合も、同一Definitionを使用するRobot個体数に比例して下位Registry Countを増減させない。
5. **Model RegistryのReference Counting採用可否・Acquire単位は現時点で未確定とする。** 「登録済みDefinitionを`const*`でBorrowできること」と「複数の独立OwnerがModel RegistryへのReference Rightを取得・返却すること」は別である。Geometry Registry等の実装と整合させつつ、実際に必要となる複数Owner / 最終Releaseの利用例から決める。Model Identity Keyの具体表現、同名異Config、ID再利用時の保証も実装時に決める。
6. **機種固有の個体状態は引き続きApplication側に置く。** Robot個体は、Model Definitionへの生存期間が保証された参照と、自身の`robot_type_current_posture_t`相当の状態を持つ。Engine共通の`render_model_instance_t`をこのためだけに新設しない。

### Context / Change Reason

2026-10-24の先行Decisionでは、`render_model_t`の意味を「共有可能で不変の描画設計情報」へ更新したが、名称は以前のままであった。また、共有ModelのLifetimeをApplicationが保証し、直接Borrowすることを主としていた。

Model Definitionが一つの描画個体に属さず、複数のRobotが利用することが明確になった段階で、Identity・Lifetime・不変のBorrowを取り扱う場所が必要になった。既存GLCEでは、Geometry、Material、Texture等についてRegistryがResource Identityと長寿命Ownershipを管理している。Model Definitionにも同様のOwner境界を与えることで、ApplicationにModelの実体所有・直接Destroyを要求せずに済む。

また、単に`render_model`と呼ぶと個体ごとの姿勢が変わるModelを想起させる。`definition`と明示することで、固定Coordinate Tree、Mesh構成、Coordinate ID対応が設計情報であり、姿勢はApplication側の個体情報であるという対比が型名から読み取れる。

### Rationale

- Modelの**設計情報**と個体ごとの**現在状態**を、名前・Ownership・Mutation Scopeで区別できる。
- RegistryのIdentity / Lifetime Authorityと、Definitionの不変DataのAuthorityを重複させずに済む。
- Registryからの`const*` BorrowとOpaque Typeによって、利用側へ可変内部構造を公開しない。
- Model単位の下位Resource Reference Rightを、個体数と無関係に保てる。
- 将来のModel CacheやModel Registry Countを可能にしつつ、現段階でConfig内容HashやGeneric Instancingを先行導入しなくて済む。

### Considered / Rejected or Deferred Alternatives

- **従来の`render_model_t`という名称を維持する:** Runtime個体状態との意味の混同を避けるため変更する。
- **`render_model_instance_t`を同時に導入する:** 機種固有PostureはApplication側で保持できるため採用しない。
- **ApplicationがDefinition実体を直接所有・直接Destroyする:** RegistryにIdentityとLifetimeを集中させる方針へ変更する。
- **同じConfig内容のModelを自動的に同一Objectと認定する:** KeyとConfig一致判定のContractを未確定のまま実装しない。
- **Model RegistryへGeometry Registryと同一のReference Countingを無条件に採用する:** その要否と所有者数の要件は別途決定する。

### Consequences

- Header / Source / API / 型名の`render_model_t`を`render_model_definition_t`へ置き換える。`render_model_config_t`、`model_transform_tree_t`等の関連型は、名前が長くなるという理由だけで機械的に改名しない。
- Model RegistryをResource Managerが所有するTargetとする。`const*` BorrowはRegistryのLifetime Contractに従う。Modelの単独DestroyとRegistry管理の最終Releaseが競合する公開経路を設けない。
- `xxx_mesh_t`はResource IDを表すValue Type、Meshに対応するCoordinate IDはDefinition内部のIndex対応配列、固定TransformはDefinitionが所有するTreeに配置するという先行Decisionを維持する。
- 参照中のDefinitionやFrame Packetを残したまま最終Releaseしない責務と、RegistryによるReference Count保証は混同しない。Model Registry Countが未導入なら、ApplicationがModelを借用する期間を明示して保証する。
- Model Pipeline / Model RegistryのRegistration・Releaseの詳細は、Resource Manager / Pipeline再編と合わせて設計する。

### Supersession / Related Decisions

- **2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」:** 不変性・共有・配列対応等の意味を維持し、`render_model_t`という名称と、`render_model_definition_t`を新設しないという当時の記載を本Decisionで変更する。**これは第二のDefinition Objectを追加するのではなく、既存Modelの改名である。**
- **2026-10-24「個体姿勢から描画Matrixへの変換はApplication固有Moduleが担当し、Render PacketをFrontendの入力境界とする」:** PostureとPacketの責務は維持し、参照されるModel型名を新名称として読む。
- **2026-10-18「Model ImportをResource Dependency解決の入口とし、Model単位のReference LifecycleをRegistry Reference Countingで管理する」:** 下位Resourceの権利集合と重複排除を維持し、Model自体のIdentity / 実体OwnerをModel Registryへ配置する。

### Revisit Conditions

- Config内容による自動共有・Hot Reload・Runtime差替え・複数Ownerの権利移転が必要になった場合。
- Borrow Pointerの安定性やID再利用の保証が、実用途のSafety Contractでは不足する場合。
- Render Model Definition以外に共有される不変Model Descriptorが現れ、名称・責務を再編する必要が生じた場合。

### Related Documents

- `glce_renderer_resource_model_workplan.md`
- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: ApplicationがBackend ContextとResource Managerを所有し、Renderer Frontendを描画実行へ専念させる

**Status:** Superseded in Part（Resource Managerと描画専用Frontendの構成は2026-10-25に撤回。Backend ContextのApplication所有は維持）  
**Update (2026-10-27):** Resource Managerの長寿命Owner化とFrontendを描画専用へ制限する判断は2026-10-25のDecisionで置換済み。Backend ContextをApplicationが所有しFrontendがBorrowする判断は維持する。
**Date:** 2026-10-24  
**Scope:** Application / Renderer Backend Context / Renderer Resource Manager / Renderer Frontend / Shader / VBO Manager / Registry / Lifetime / Dependency Direction

### Decision

1. **ApplicationをRenderer関連長寿命ObjectのComposition Rootとする。** Applicationは`renderer_backend_context_t`相当のBackend Context、Renderer Resource Manager、Renderer Frontendをそれぞれ一意に所有し、生成・使用・破棄順序を決定する。Backend Contextの具体型名は既存Sourceの名称に従い、概念説明のための別Objectを増やさない。
2. **Shader以外の長寿命Renderer Resource群は、Application所有のRenderer Resource Managerが所有する。** 対象はGeometry / Material / Texture / Model Definitionの各Registry、および各Mesh SliceのVBO Manager等のResource Storage管理機構である。Registryは個別Resource Identity・Reference Count・実体OwnershipのAuthorityを維持し、VBO ManagerはGPU Buffer / Allocation StorageのAuthorityを維持する。Resource ManagerはそれらのLifecycleとResource取得・返却の入口を統括する。
3. **Renderer FrontendはShader / VAO等の描画状態を所有し、描画操作の入口となる。** FrontendはRender Packetの描画、Shader Bind / Uniform / Render State / Drawを担当する。Geometry / Material / Model等の長寿命登録・参照数・最終ReleaseのOwnerにならない。FrontendがResourceを**利用**することと、そのResourceを**所有・管理**することを区別する。
4. **FrontendはResource Managerが所有するResourceを必要な操作でBorrowする。** 特にShaderのVAO生成でVBO Managerを利用でき、描画ではResource IDから描画に必要な情報を取得できる。ただしResource ManagerがShaderを所有する、あるいはShader / Registry / Pipeline同士が相互依存する構造にはしない。Borrowed Pointerを長寿命Fieldへ保持するか否かはAPIごとの必要性から判断し、不要な常設依存を作らない。
5. **Backend ContextをApplicationが独立して所有し、Resource ManagerとFrontendは必要なGPU操作でBorrowする。** Backend ContextのLifetimeは両者より長くする。Shader側のOperation-scoped Borrowという先行判断は維持し、必要なOperation引数でContextを渡す。BackendのGPU操作はContextが有効かつ適切な実行状態であることを前提とする。
6. **初期化・破棄の基本順序を明示する。** 生成は原則として`Backend Context → Resource Manager（VBO Manager / Registry）→ Renderer Frontend（Shader / VAO）`、破棄はFrontendのShader / VAOを先に終了し、次にResource ManagerのModel Registry → 下位Resource Registries / VBO Managersを終了し、最後にBackend Contextを終了する。個々のAPIが要求するContext Current条件、借用有効期間、失敗時部分構築Rollbackは実装で確認する。
7. **Resource Managerは汎用Resource Systemの導入ではなく、既存のShader別Vertical Sliceが持つResource Owner群のComposition / Lifecycle責務として設ける。** Registryを一つの万能Registryへ統合したり、既存Stateless Loader / Import PipelineをStateful化したりしない。

### Context / Change Reason

2026-10-20～21の判断では、Frontendを先に成立させるため、Backend Context、Untextured VBO Manager、Registry、ShaderをFrontendへ直接集約した。この構造でUntextured Meshの描画経路を成立させ、Resource Managerの導入は当時の要件が具体化するまで保留した。

その後、Reference Countingの導入が完了し、共有・不変のModel Definition、Model Registry、Model Pipeline、複数個体のPostureとRender Packetが具体化した。この段階では、Resourceの登録 / Acquire / Final Releaseと、描画の実行を一つのFrontendへ閉じ込める必然性が弱くなった。FrontendがRenderer Resourceの巨大な上位Ownerを兼ねるより、Resource Ownerを独立させ、FrontendへDrawの責務を集中した方が、各Moduleの役割とLifecycleが整合する。

Resource ManagerがVBO Managerを所有するとShaderのVAO生成でVBOをBorrowする必要が生じるが、ApplicationがFrontendとResource Managerを双方所有すれば、そのBorrowと破棄順序は明示的に成立する。さらにBackend ContextをFrontendが所有したままでは、Resource Managerの初期化にContextが必要である一方、FrontendのShader初期化にはResource ManagerのVBO Managerが必要というConstructor順序の循環が生じ得る。ContextをApplicationの直接Owned Objectへ移すことで、双方のComplete Constructorを独立した順序で実行できる。

### Rationale

- ResourceのIdentity / Ownership / Lifetimeと描画実行の責務を分離できる。
- Model Registryと既存Resource Registry群を、Shader・Frontendとは独立したResource管理Domainにまとめられる。
- Renderer Frontendの変更をShader / VAO / Render Packet / Drawに集中させられる。
- Backend ContextのLifetimeがResource Manager・Frontendの双方より長いことをApplicationが明示できる。
- VBO ManagerをResource StorageのOwnerへ寄せ、Shaderによる非所有利用と整合させられる。
- Backend ContextをFrontendから独立させることで、Resource ManagerとFrontendのConstructor間の循環を避けられる。
- 各Vertical SliceのRegistry / Pipelineを維持し、必要な部分だけをApplicationでCompositionできる。

### Considered / Rejected Alternatives

- **FrontendがRegistry / VBO Manager / Backend Contextまで直接所有し続ける:** Untexturedの先行構築には合理的だったが、Model RegistryやResource Lifecycleが具体化した現段階では描画とResource管理のOwner責務が混在する。
- **FrontendがBackend Contextを所有したままResource Managerを独立させる:** Resource ManagerのGPU初期化とShaderのVBO Borrowが互いの生成順に依存するため採用しない。
- **Resource ManagerがShader / VAOまで所有する:** 描画状態のLifecycleをResource管理責務へ混在させるため採用しない。
- **Applicationが個別Registry / VBO Managerをすべて直接所有する:** ApplicationのComposition負担と個別Release順の知識を増やすためResource Managerを設ける。
- **新しいGeneric Mesh / Registry / Renderer Abstractionを先行構築する:** 実際に成立した各Vertical Sliceの責務分離を維持する。

### Consequences / Implementation Contract

- `renderer_frontend_t`のOwned Fields、Create / Destroy、Import / Release API、ShaderのVBO Borrow、Context Borrow、既存Application Call Siteを段階的に変更する。実装上の一時的な旧所有は移行中の状態として扱い、**VBO Manager / Registry / Backend Contextの二重Ownerを発生させない**。
- Resource ManagerはContextを作成・破棄しない。Renderer FrontendもContextを作成・破棄しない。ApplicationだけがContextの最終Lifetime Authorityを持つ。
- Renderer FrontendがResource IDから描画情報を取得するためのRead API / Borrow Boundaryを用意する。Resource Managerの内部Registry PointerやVBO Managerを無制限に公開するのではなく、必要な契約をAPI単位で決める。
- Model RegistryをResource Manager配下へ配置し、完成済みModel Definitionの`const*` Borrow、Identity / Lifetimeを管理する。
- Model Registryの解放はGeometry / Material Registryの解放より前に行い、保持している下位Reference Rightを返却する。
- Shader / VAOの終了は、それらがBorrowしたVBOおよびContextの終了より前に行う。
- 最新のSource SnapshotはFrontEnd直接所有の旧構造であり、本DecisionはSource実装済みを意味しない。実装と検証はUntextured Sliceを先行させる。

### Supersession / Related Decisions

- **2026-10-20～21「Renderer Frontendを先行確立し、Untextured Meshの描画経路をFrontendへ直接集約する」:** FrontendがBackend Context / VBO Manager / Registryを直接所有する**最終Target**を変更する。Frontend先行で描画を成立させた理由と過去の実装経緯は履歴として維持する。
- **2026-10-19「VBO ManagerをRenderer Frontendの共通基盤とし、Shader / Resource Managerから引数でBorrowする」:** VBO Managerの最終OwnerをResource Managerへ変更する。ShaderがVBOを所有せず、必要なOperationでBorrowすることは維持する。
- **2026-10-19「Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する」:** Resource ManagerによるResource Lifecycle統括を今回採用する一方、Shader / Frontendの分離は現在の実装と新Decisionを優先して整理する。以前のStateless Mesh Renderer必須化には戻さない。
- **2026-10-21「Untextured Mesh ShaderのBackend ContextはOperation単位でBorrowし、長期保持しない」:** Operation-scoped Borrowを維持し、Borrow元のOwnerをFrontendからApplicationへ変更する。
- **2026-09-12「Backend ContextはRender Resourceがborrowする」:** Backend Contextを下位が所有しないという基本原則を維持し、上位OwnerとBorrow方式の具体化を本Decisionで更新する。

### Revisit Conditions

- Context共有・Multi-Window・複数Renderer Backendを同時に扱う要件が生じ、Application単一Ownerでは不自然になった場合。
- Resource Managerが実際に巨大なService Locatorへ肥大化し、Vertical SliceごとのOwner分離が必要になった場合。
- VAO / VBOのBuffer IdentityやContext Loss / Reloadが、現在のLifetime・Borrow契約では安全に維持できなくなった場合。

### Related Documents

- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `design_notes.md`

---

## Decision: Resource統合AcquireをModel Pipelineの内部Operationとして実装し、独立W8 Resource Moduleを先行導入しない

**Status:** Partially Superseded（独立W8 Moduleを作らない判断は維持。統合Acquireの担当は2026-10-27のFrontend Mesh Importへ変更）  
**Update (2026-10-27):** 現行ではGeometry / Materialの統合Import / AcquireはRenderer Frontend側のMesh Importが調整する。Model PipelineはFrontend公開APIを使用し、Registryを直接Borrowしない。旧W8 / W9のResource Manager前提は現在のWork Planに適用しない。
**Date:** 2026-10-24  
**Scope:** Resource Acquire / Model Pipeline / Resource Manager / Registry / Transaction / Dependency Direction / Work Ordering

### Decision

1. **Untextured Geometry / MaterialのCache Hit / Miss統合Acquireは、最初の用途であるModel Pipeline内のPrivate Operationとして実装する。** 独立したStateless Resource Acquire Moduleまたは二つのPublic API（既存用 / 新規用）を、Model Pipelineに先行して設けない。
2. Model PipelineはConfigから必要なユニークResource集合を導出し、Registryにすでに存在する場合は`acquire()`で一参照を取得し、存在しない場合は既存のGeometry / Material Import PipelineでLoad・Construct・Upload・`register()`を行う。既存ResourceのAcquireと新規ResourceのRegisterは異なるRegistry Operationであり、Model Pipeline内の統合処理がそれを隠蔽する。
3. **Model Pipelineは引き続きStatelessなTransaction Coordinatorとする。** Geometry / Material Registry、VBO Manager、個別Import Pipeline等の必要なDependencyを呼び出し時にBorrowする。Frontend全体へ依存せず、Resource Manager全体をPipelineに渡す逆向きDependencyも原則として作らない。Resource Managerが上位入口としてModel PipelineのOperationを呼ぶ構成とする。
4. Model Registryへの登録が成功したとき、完成済みDefinitionのIdentity・実体Ownershipおよび取得済み下位Resource Reference RightのLifecycleをModel Registry管理へCommitする。登録前の途中失敗では、そのOperation自身が取得した参照だけをRollbackする。下位Pipelineの失敗処理とRegistry登録後の最終Releaseを混同しない。
5. Resource KeyとLoad Fullpathを別概念として扱う。Keyの`(normalized subdirectory, resource name)`によるIdentity、Root / 配置LocationのApplication Policy、個別Loaderの完成済みPath Contractは維持する。
6. W8は独立した統合Acquire Module実装Workとしては残さず、**新しいW8をApplication所有Backend Context / Resource Manager / FrontendのOwnership再編に充てる。** Model Pipeline内の統合AcquireとModel Registry / Definition構築はW9で扱う。従来のW8という識別子の変更理由をWork Planで明示し、履歴への参照を失わない。

### Context / Change Reason

以前のWork Planでは、FrontendがRegistryとVBO Managerを一意に所有していたため、Model Pipelineへ直接それらを渡しにくく、W8で上位統合Acquire境界を先に抽出することを検討していた。しかし、統合Acquireの最初のConcrete ConsumerはModel Pipelineであり、単独の長寿命Stateや他の実利用者をまだ持たない。

今回Resource ManagerをResource Owner、Frontendを描画側とする構造へ移行することで、Model PipelineがResource Managerから必要なRegistry / VBO ManagerをBorrowして処理する依存経路を作れる。Model Pipeline内部のPrivate HelperとしてCache Hit / Missを処理すれば、Moduleを一つ増やすことなく同じ上位操作を成立させられる。

### Rationale

- 最初のConcrete ConsumerのTransaction内に、必要な統合処理を配置できる。
- 独立Moduleを設けることによるPublic Scope / Dependency / Result Domainの増加を避けられる。
- RegistryのReference Countと既存Import PipelineのOwnership Commitを維持できる。
- Resource ManagerをState Owner、Model Pipelineを短命Operationとする一方向Dependencyを維持できる。
- Model単位のユニークResource取得、Model Registry登録、Failure Rollbackを一連のTransactionとして見通せる。

### Considered / Rejected Alternatives

- **統合Acquireを独立のW8 Resource Operation Moduleにする:** 他のConsumerがまだ具体化しておらず、先行抽象化となるため採用しない。
- **Frontendが統合Acquireを提供しModel Pipelineから呼ぶ:** Resource OwnerをFrontendから分離する新構造に反し、逆依存 / 循環の原因になる。
- **Model PipelineがResource Managerを丸ごと引数としてBorrowする:** 上位State Ownerへの依存となるため、必要なRegistry / VBO Manager等の具体的Dependencyを渡す構造を優先する。
- **モデルのImport成功前に下位参照権を別のOwnerへ無条件にCommitする:** RollbackとFinal Releaseの境界が不明確になるため採用しない。

### Consequences

- W8のDone GateはContext / Resource Manager / Frontendの分離、Create・Destroy、Borrow、Untextured描画回帰へ変更する。
- W9のDone GateにはModel Registry、Model Definition、Model Pipeline内部Acquire、下位Resource Reference Rightの取得・返却 / Rollbackを含める。
- 将来、Line / Point / UIやModel以外のConsumerにも統合Acquireが必要になった場合は、その実利用と重複処理を確認してから共通Moduleへ抽出できる。今回のPrivate Helperを全Slice共通抽象として固定しない。
- 旧`application_renderer` / `render_resources`は、後続Slice移行を終えるまで実装資料として保持する。

### Related Documents

- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `design_notes.md`

---

## Design Candidate (Deferred): Render Packetで同一Meshに複数Model Matrixを対応付けるGrouped Representation

**Status:** Deferred / **Not yet accepted as implementation contract**  
**Date:** 2026-10-24  
**Scope:** Render Packet / Draw Entry Representation / Instancing / Render Pass / Ordering

### Candidate

同じ`xxx_mesh_t`を複数の個体・Coordinateで描画する場合、Render Packet内で`mesh + model_matrix`の組を毎回重複させず、**一つのMesh（または同等の描画Resource状態）に複数の解決済みModel Matrixを関連付ける**方式を候補として記録する。概念上、GroupはMeshとMatrix配列からなる。

例えば6種類のMeshからなるRobotを100台描画する場合、Flat Entry方式では600個のMesh＋Matrix対応を保持するのに対し、Group方式では最大6つのMesh Groupに合計600個のMatrixを持たせられる。ただしこれは**Packet内でのMesh Metadataの重複を削減する案**であり、Registryが所有するGeometry / Material実体や、個々のModel Matrix計算がなくなることを意味しない。また、GroupだけではDraw Callの数は減らず、GPU InstancingにはShader / Buffer / Backend対応が別途必要となる。

### Why Deferred

- 現在のModel Pipeline / Registry / Resource Managerの完成には、PacketのPhysical Layout決定を必要としない。
- 透明物・UI・Pass固有の描画順序では、同一Meshの全Instanceを連続して描画できない場合がある。
- Flat EntryとGrouped Entry、MatrixをInline / 別配列に保持する方式、Copy / Borrow、Frame AllocationとReset、Resource StateのGrouping Key、Batchingの実際の効果は未評価である。
- **Render Passの組み立てと描画対象の選択はApplication Policy**であるという確定判断を変更しない。
- Model Definition内部のMesh配列とCoordinate ID配列を、Packet最適化のために直ちに一対多へ変更しない。

### Consequence / Revisit

W10の最小Render Packet設計時にFlat / Groupedの両案を比較し、必要なData Modelを確定する。**Grouped Representationを今回の必須仕様として実装・公開APIへ固定しない。** 確定した時点で新しいDecisionを追記し、Work Planの実装Taskへ昇格させる。

### Related Documents

- `glce_renderer_resource_model_workplan.md`
- 2026-10-24「個体姿勢から描画Matrixへの変換はApplication固有Moduleが担当し、Render PacketをFrontendの入力境界とする」

---

## Decision: Renderer FrontendをRenderer SubsystemのOwnership Rootとし、Modelの所有をApplication / Sceneへ分離する

**Status:** Partially Superseded（Frontend / Registry / Backend ContextのOwnership判断は維持。Model関連型の名称とField責務は2026-10-28 Decisionで更新）  
**Update (2026-12-01):** FrontendをComposition / Ownership Rootとする原則は維持する。Shaderが持つProgram / VAOのAuthorityのうちVAOをRender Resourceの直接所有へ移す。2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」を参照。Backend ContextやModelのOwner変更は今回の対象外。  
**Update (2026-10-28):** 本Decisionの`render_model_t`という共有描画設計情報の呼称、およびMeshとCoordinate IDの対応を同Objectで持つ想定は更新された。組立図の`model_assembly_config_t`と解決済みResource参照の`model_resource_map_t`を分け、個体状態は従来どおりApplication側で管理する。Renderer FrontendはCoordinateを知らず、Geometry / MaterialのResource AuthorityはRegistryに残る。  
**Update (2026-10-27):** FrontendによるRegistry / VBO Manager / ShaderのCompositionとBackend ContextのApplication所有を維持する。旧Decisionが許容していた「汎用Model型・Model構築処理のEngine内配置」は2026-10-27のTargetでは採用せず、Model DomainをEngine全体から分離する。ただしSourceの移行は未完了。
**Date:** 2026-10-25  
**Scope:** Renderer Frontend / Renderer Backend Context / Resource Manager廃止 / Shader / VBO Manager / Resource Registry / Model Definition / Application / Scene / Resource Reference Right

### Decision

1. **Renderer FrontendをRenderer Subsystemの長寿命なComposition / Ownership Rootへ戻す。** 各Mesh SliceのGeometry Registry、Material Registry、必要なTexture Registry、VBO Manager、および描画用Shader / VAOは、Renderer Frontendが直接または所有する下位Moduleを通して管理する。各Registryが持つResource Identity・実体Ownership・Reference CountのAuthority、VBO Managerが持つBuffer / AllocationのAuthority、Shaderが持つProgram / VAOのAuthorityは変更しない。Frontendによる所有は、それらの下位Moduleの処理をFrontendへ移植することを意味しない。
2. **新設した`renderer_resource_manager_t`相当のResource Managerを最終Architectureから廃止する。** RegistryやVBO Managerを集約するためだけの中間Owner、あるいは個別Resource APIを転送するFacadeは設けない。Renderer Frontend自身がCompositionと、必要なResource操作・Draw操作の上位入口を担う。別名の`Renderer System`を新設してFrontendと二重に統括させることもしない。
3. **Renderer Backend Contextは引き続きApplicationが所有し、Renderer Frontendが必要なOperationでBorrowする。** Contextを独立させた判断まで一律に巻き戻さない。ApplicationがRenderer内部のRegistry / VBO Manager / Shaderを個別生成・破棄することは要求しない。基本的な長寿命生成順は`Backend Context → Renderer Frontend`、破棄順は逆とする。Contextの必要なCurrent状態や具体的なBorrow Contractは従来どおり各APIで保証する。
4. **Renderer Subsystemの内部ではGeometry ID、Material ID、Texture ID等を基本的なResource識別子として扱う。** Renderer Frontend、Registry、VBO Manager、Shader / Backendの責務は、この描画Resource Domainで成立させる。Renderer FrontendおよびResource Manager相当の下位機能へ、Model Identity、Model Registry、Scene、Robotの現在姿勢等のApplication側概念を持ち込まない。
5. **共有Model Definitionの長寿命OwnerはApplication / Scene側とし、Engine内のModel Registryを新設しない。** Sceneまたはその役割を担うApplication側Ownerが共有Modelの実体とLifetimeを管理し、複数の個体が同じModelをBorrowする。Modelの共有は、必ずしもRegistryによるIdentity、Model ID、Model Reference Countingを必要としない。Sceneを超える共有Ownerが具体的に必要になったときには、Application側の所有構造を再評価する。
6. **共有Modelの型名は`render_model_t`とし、完成後は不変な描画設計情報として扱う。** 2026-10-24に採用した`render_model_definition_t`への一律改名方針は撤回する。`render_model_t`は引き続き、Mesh構成・MeshとCoordinate IDの対応・固定Coordinate Tree等を持ち、個体固有のCurrent Posture、World配置、Visibilityを所有しない。汎用的な型・構築操作はEngine側に置き得るが、**型をEngineが定義することとObjectのLifetimeをEngineが所有することを同一視しない**。`render_model_t`の最終的なsource配置・公開APIは実装経験により再評価可能とする。
7. **Model ImporterはRenderer内部のResource管理とは独立した、長寿命Stateを持たない構築処理として扱う。** 当面はApplicationが用意した構築済み`render_model_config_t`を入力とし、Loaderの追加は後続とする。Importerは必要な下位Resourceを取得して共有Modelを構築し、そのOwnershipをApplication / Sceneへ移す。下位RegistryのCache Hit / Miss、Model内で重複するResourceのReference Right取得、失敗時Rollback、Model終了時の参照返却は必要だが、**それらを理由にResource ManagerやModel Registryを復活させない**。ImporterとRenderer Frontendの間で必要なResource OperationをどのAPIへ置くかは、具体的なImport実装時に決める。
8. **Model単位のResource Reference Rightと、Registryが所有するResource実体を区別する。** 同一共有Modelを複数個体が利用しても、その個体数分だけ下位RegistryへAcquire / Releaseを行わない。Modelを所有するApplication / Sceneは、Modelの利用終了と下位Resource Reference Right返却を、Renderer Frontendの終了前に完了させる。参照権の詳細な保持表現・Release API・失敗時のTransactionは実装時のContractとして確定する。
9. **今回のOwnership再編はRender Packet / Render Pass / 描画順序の具体的Data Modelを確定しない。** Applicationが姿勢、描画対象、将来のPass構成Policyを決め、Renderer側がDrawを実行する基本境界は維持する。Model内の描画順序、Model Array / Mesh Draw Entry、PacketのFlat / Grouped構造等は、Modelの構築・所有を成立させるための前提条件にしない。

### Target Ownership / Responsibility（概念構造）

```text
Application
├── Renderer Backend Context                  [Owned]
├── Renderer Frontend                         [Owned]
│   ├── Geometry Registries                   [Owned / each registry owns resources]
│   ├── Material Registries                   [Owned / each registry owns resources]
│   ├── Texture Registry                      [Owned as needed by mesh slices]
│   ├── VBO Managers                          [Owned / GPU buffer storage]
│   └── Shaders / VAOs                         [Owned / drawing state]
│
└── Scene / Application-owned Model storage   [Owned]
    ├── render_model_t A                       [shared immutable definition]
    ├── render_model_t B                       [shared immutable definition]
    └── individual objects                     [posture / placement; borrow models]

Model Importer                                [Stateless operation]
    ├── consumes model config
    ├── acquires or imports Renderer resources through explicit APIs
    ├── constructs render_model_t
    └── transfers completed Model ownership to Application / Scene

Renderer Backend Context                      [Application-owned; borrowed by Renderer]
```

この図は最終的なOwnerの区分を表す。実装時の個別Field配置、各Mesh Sliceの具体的な構成、Importerが利用する公開APIのSignatureを固定するものではない。`render_model_t`がRenderer Resource IDを内部に保持することと、Renderer FrontendがModelのIdentity / Lifetimeを管理することは異なる。

### Context / Change Reason

2026-10-20～21時点のRenderer Frontendは、Backend Context、VBO Manager、Geometry / Material Registry、Shaderをまとめて所有し、Untextured Meshの描画経路を成立させていた。その後、Resource LifetimeとDraw責務をより明確に分離し、共有ModelやRender Packetへ発展させる意図で、2026-10-24にはBackend ContextとResource ManagerをApplication所有へ移し、FrontendをShader / Drawに限定するTargetを採用した。実際にBackend ContextとResource Ownerを移動する実装も進んでいる。

しかし、Model Registry、Model Pipeline、Model向けResource Acquire、Draw Data Getter、Render Packet、Render Passを続けて検討する過程で、どのModuleが何を知るべきかが不明瞭になった。特にResource ManagerへModel Import・Model Registry・Model解決済みDraw Dataを統合しようとすると、Renderer Resource IDの世界と、Scene / ModelというApplication側の構成・Identityの世界が混在する。また、Registry群をResource Managerへ移すと、Frontendから描画Resourceを参照するための転送APIが必要になり、Applicationが複数のRenderer関連Ownerを組み立てる負担も増えた。

Renderer Resourceの実体とReference Countは既存Registryが管理でき、複数Model間のResource共有も各RegistryのReference Countingで成立する。Renderer FrontendをRenderer SubsystemのRootと捉えれば、既存のRegistry / VBO Manager / Shaderを自然に束ねられ、Applicationはそれらの内部生成・破棄順序を知らなくて済む。

さらに、ModelはRendererのResource Identityより上の、Application / Sceneが扱う描画設計情報であると整理した。Modelの型やImporterをEngineが提供することは可能でも、Modelの実体をEngine側Registryへ登録して管理する必要はない。Sceneが共有Modelを直接所有すれば、Model RegistryのIdentity・Reference Countを先行して設計する必要もなくなる。

このため、Renderer FrontendのOwnershipを以前の構造へ戻す一方、**Backend ContextのApplication所有**と、**共有ModelのApplication / Scene所有**という今回得られた境界は維持する。過去の構造へ無条件に戻すのではなく、実装経験から必要性を確認できなかった中間抽象化を取り除く判断である。

### Rationale

- Renderer Subsystem全体のCompositionを一つのRenderer Frontendへ閉じ、Applicationから内部Registry・VBO・Shaderの生成順序と破棄順序を隠せる。
- 各Registry / VBO Manager / Shaderが既に持つAuthorityを尊重し、単なるObject集約や転送のためのResource Managerを増やさずに済む。
- Modelという上位概念がRenderer Resource管理へ侵入せず、描画Resource DomainとApplication / Scene Domainの責務が分かれる。
- 共有ModelのLifetimeをSceneが保証することで、Model Registry / Model ID / Model Reference Countingの追加設計が不要となる。
- 元のFrontend中心構造で成立していた使いやすさを回復しながら、Backend Contextの独立したLifetimeと、共有Modelの不変性は維持できる。
- 個々のModuleの局所的な単純化ではなく、Renderer全体のDependencyとPublic APIの総量を抑制できる。

### Considered / Rejected Alternatives

- **ApplicationがRegistry、VBO Manager、Shaderをすべて直接所有する:** Resource Managerは不要になるが、ApplicationがRenderer内部構成と生成・破棄順序を知る必要がある。Engine利用者へComposition負担を移すため採用しない。
- **ApplicationがResource Managerと描画専用Frontendを別々に所有する:** Ownershipの分離は明確だが、Resource Manager固有の責務を必要とする具体的な要求がなく、追加の長寿命OwnerとResource転送境界が生じるため採用しない。
- **Resource ManagerへModel Registry / Model Import / Model Draw Data解決を集約する:** Renderer ResourceのIdentity / LifetimeとApplication固有のModel / Scene構成の責務が混在するため採用しない。
- **Frontendとは別に`Renderer System` Rootを追加する:** Renderer Subsystemを成立させるCompositionが既存Frontendと重複するため、別のRoot Moduleは設けない。
- **ShaderをFrontendから移してApplicationへ直接所有させる:** Shader / VAOは描画実行と結びつき、ApplicationへRenderer内部のLifecycle責務を漏らすため採用しない。
- **Model RegistryをEngine内に新設し、ModelをResource Manager配下で所有する:** Sceneが共有Modelを所有でき、Model RegistryによるIdentity・Reference Countingを必要とするConcrete Use Caseがないため採用しない。
- **Renderer FrontendへBackend ContextのOwnershipも戻す:** 本Decisionの必須変更ではない。Contextの独立とResource Owner再編は別問題であり、ApplicationがContextを所有する現在の判断を維持する。

### Consequences / Implementation Contract

- 新設したResource ManagerのOwned FieldsをFrontendへ移管し、Resource Manager Module・関連Wrapper API・Application側のResource Manager Lifetime管理を段階的に撤去する。二重Ownerを作らず、移行中も既存Untextured描画の動作を維持する。
- Renderer FrontendのCreate / Deinitializeは、必要なRegistry・VBO Manager・Shaderの成立とCleanupを内部で管理する。Backend Contextは引き続きApplicationのOwnerであり、Frontendは必要なOperationでBorrowする。
- Geometry / Material / Texture Registryと既存の個別Import Pipelineは継続する。登録済みResourceのAcquire、未登録ResourceのImport / Register、Reference RightのReleaseをModel Importerからどう利用するかは、FrontendとImporterの実際のOperation Contractを確認して最小限のAPIを設ける。
- ResourceのAuthorityはRegistry / VBO Managerに残す。Frontend所有へ戻すことによってReference CountのAuthorityやGPU Allocation AuthorityをFrontendへ移さない。
- Model Registryを新設せず、Modelの生成後はApplication / SceneへOwnershipをCommitする。SceneがModelを参照中の個体・PacketのLifetimeを保証し、Scene終了時などに下位Reference Rightを返却してからModelを破棄する。
- 既存の共有Model構造（Opaque / Immutable / MeshとCoordinate IDのIndex対応 / 固定Coordinate Tree / 個体姿勢はApplication）は維持する。型名は`render_model_t`を使用する。`render_model_definition_t`への改名作業を本Decisionで要求しない。
- Model ImporterがConfig Loaderを必須とすることはない。当面は構築済みConfigからEnd-to-EndのModel Import・Reference Right返却を成立させる。
- Renderer FrontendのDraw API、Render Packetの具体Representation、Render Passの具体的実装は本Decisionでは変更・確定しない。ModelをRendererへ持ち込まない境界を守ったうえで、実際の描画統合時に決める。
- 本Decisionは**Target Architectureの確定**であり、旧Owner配置からのSource移行・Build / Runtime検証が完了したことを意味しない。

### Supersession / Related Decisions

- **2026-10-24「ApplicationがBackend ContextとResource Managerを所有し、Renderer Frontendを描画実行へ専念させる」:** Resource Manager所有、FrontendからRegistry / VBO Managerを分離する部分を本Decisionで置換する。Backend ContextのApplication所有と、ShaderがVBOをBorrowする基本方針は維持する。
- **2026-10-24「共有描画設計情報を`render_model_definition_t`と呼び、Model RegistryをIdentity / Ownership / const Borrowの境界とする」:** `render_model_definition_t`への改名とModel Registry設置を撤回する。不変な共有描画設計情報、Mesh / Coordinateの固定構成、個体姿勢のApplication所有は維持する。
- **2026-10-24「Resource統合AcquireをModel Pipelineの内部Operationとして実装し、独立W8 Resource Moduleを先行導入しない」:** 最初の用途に即したPrivate Acquire処理とStateless Importerの考え方は維持する。ただしResource ManagerがModel Pipelineを呼び出し、Model Registryへ登録する構成および当時のW8 / W9 Owner前提は本Decisionで置換する。作業順序の詳細はWork Planで更新する。
- **2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」:** `render_model_t`の型名、共有・不変性、Mesh / Coordinate対応、Resource実体はRegistryが所有するという判断を維持する。Modelの最終OwnerはScene / Applicationと明示する。
- **2026-10-24「個体姿勢から描画Matrixへの変換はApplication固有Moduleが担当し、Render PacketをFrontendの入力境界とする」:** Posture / MatrixとRenderer Drawの責務分離は維持する。Packetの形式・順序・Passは引き続き後続設計とする。
- **2026-10-20～21「Renderer Frontendを先行確立し、Untextured Meshの描画経路をFrontendへ直接集約する」:** Registry / VBO Manager / ShaderをFrontendが所有する考え方を再採用する。ただしBackend ContextまでFrontendが所有する旧実装を丸ごと復元する判断ではない。
- **2026-10-19「Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する」および「VBO ManagerをRenderer Frontendの共通基盤とし、Shader / Resource Managerから引数でBorrowする」:** Resource Managerを最終的に置く前提を変更し、FrontendがRegistry / VBO / Shaderをまとめる構造へ整理する。Registry / VBO / Shaderの各AuthorityとStateless Pipeline自体は維持する。

### Revisit Conditions

- Renderer FrontendとRegistry / VBO Manager / ShaderのLifetimeを独立させる必要性が、実際の利用やContext Recovery等で確認された場合。
- Scene単位のModel Ownershipでは複数Scene間の共有、Hot Reload、Object交換、Model同一性管理等の要求を満たせなくなった場合。
- Model ImporterとRenderer FrontendのResource Operation境界が実装上不自然となり、独立したOrchestrationまたはOwnerが明確な価値を持つことが確認された場合。
- Renderer FrontendのPublic APIが肥大化し、単なる転送ではない独立責務を持つModule境界が実装経験から見つかった場合。

### Related Documents

- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `design_notes.md`
---

## Decision: Application–Engine間の描画InterfaceをMesh単位とし、Model概念をEngine全体から分離する

**Status:** Accepted / Target Architecture（Model関連Moduleの配置移行は未完了）  
**Update (2026-10-28):** `render_model_t`のResource参照責務を`model_resource_map_t`へ、`render_model_config_t`の組立図責務を`model_assembly_config_t`へ整理する。Renderer FrontendのMesh + Matrix境界、MeshがCoordinateを知らない原則、およびModel DomainをEngine外へ移すTargetは維持する。  
**Update (2026-11-02):** Application側Model Domainの具体的配置は2026-11-02「Model Frameworkを製造業のAssembly概念を主軸に構成し、Scene固有の表示責務から分離する」および2026-11-02「AssemblyをUntextured / Textured Modelの独立Sliceに分離し、同一Model内の混在を禁止する」で更新。Renderer FrontendのMesh + Matrix BoundaryとEngineからのModel Concept分離は維持する。  
**Date:** 2026-10-27  
**Scope:** Application / Engine Boundary / Renderer / Mesh / Model / Semantic Ownership / Module Placement

### Decision

1. **ApplicationとEngineの間で描画Resourceを取り扱う主要なSemantic Unitを`xxx_mesh_t`とする。** ApplicationはMesh Configを使ってMeshをImportし、完成したMeshと描画用Matrixを渡してRenderer Frontendへ描画を要求する。Renderer Frontendの公開APIは、ApplicationのModelやRobotを入力として要求しない。
2. **EngineのRenderer Resource Domainでは、Geometry ID、Material ID、必要に応じてTexture ID等を内部のResource識別子として扱う。** RegistryがResourceの登録Identity、実体Ownership、Reference Count等のAuthorityを持ち、Renderer FrontendはMeshから必要なIDを取り出してRegistry / Shader / VBO Manager等へ処理を委譲する。
3. **`xxx_mesh_t`は、これらのResource IDとMesh種別固有の描画属性をまとめる非opaqueなValue Typeとする。** MeshはResource実体を所有せず、Model Identity、Coordinate ID、Coordinate Tree、姿勢等のModel固有情報を持たない。Meshを値CopyしてもRegistryのReference Rightは増えない。
4. **将来的にはRenderer Subsystemに限らずEngine全体からModelというDomain Conceptを分離する。** Model、Model Config、Model内のCoordinate HierarchyとBinding、機種固有の姿勢、およびModel ImportのOrchestrationは、Applicationまたは今後必要性が確認されたApplication側の中間層が担当する。Engineは汎用MathやRenderer Resource Operationを提供しても、Model固有のIdentity / Storage / Lifecycle / Configurationを知る必要はない構造をTargetとする。
5. Engineに現在存在する`resources/render_model/`、`render_model_config`、`model_transform_tree`等は、**移行前の実装**として当面利用できる。2026-10-27時点で動作確認できたEnd-to-End経路を壊してまで即時移動しない。責務が成熟した段階で、関連ModuleをまとめてApplicationまたは適切な中間層へ移す。
6. Mesh境界はResource IDの実体をApplicationから完全に隠すという意味ではない。`xxx_mesh_t`の公開FieldにはGeometry ID / Material IDが存在し得る。決めているのは**APIの操作単位とConceptの所属**であり、IDの物理的な可視性を直ちに変更することではない。

### Context / Change Reason

従来のModel Pipelineでは、Application側からGeometryとMaterialを個別にImportし、取得したIDを組み合わせてMeshを構築していた。さらにRender ModelとCoordinate TreeのModuleをRenderer Resource配下に配置していたため、Modelという上位の描画構成概念がEngineのRenderer Domainへ入り込みやすかった。

この構造を見直す過程で、Rendererが必要とするのは、実際には「何のGeometryとMaterialで、どのMatrixを使って描画するか」という情報であり、Robot、Model、関節、Model内のCoordinate Index等を理解する必要がないと確認した。

そこで、描画Resourceの構成とModelの空間構成の境界を`Mesh`に置いた。MeshはGeometry / MaterialのIDを組み合わせる単純なValue Typeであり、Renderer FrontendはMesh単位のImport / Release / Drawを提供できる。

2026-10-25のDecisionでは、Renderer SubsystemからModelの所有を外し、汎用的なModel型や構築機能はEngine内に置く余地を残していた。今回、その**最終的な所属方針をさらに明確化し、Engine全体からModel Domainを分離する**方向へ変更した。

### Rationale

- RendererがModelやCoordinate TreeのRepresentation・Identity・Lifetimeへ依存せず、描画Resourceに集中できる。
- Application側はGeometry Registry / Material Registry / VBO Manager等の実装詳細を知らず、Meshを取得して組み合わせられる。
- Model / Robot固有の構成や姿勢が変わってもRenderer FrontendのResource APIを変更する必要性を低減できる。
- Engineの内部では既存のResource IDとRegistryのAuthorityを維持でき、新しいModel向けRegistryやManagerを設けずに済む。
- ApplicationとEngineの間に将来中間層を設ける場合も、Mesh Interfaceを保ったままModel関連Moduleの配置だけを再検討できる。
- 現在動作するVertical Sliceを移行期の実装として認め、完成済み機能の解体を先行しない。

### Rejected / Deferred Alternatives

- **Renderer Frontendに`render_model_t`を渡し、ModelのMesh列挙やCoordinate Treeを解釈させる。** 描画実行に必要のないModel DomainのSemanticがRendererへ流入するため採用しない。
- **Model PipelineへRenderer内部のGeometry / Material Registryを直接公開する。** Renderer Ownership Boundaryを弱めるため採用しない。
- **Engine内に汎用Model Registry / Model Resource Managerを設ける。** Application側でModelのLifetimeを管理でき、Renderer ResourceとのAuthority重複を生むため現時点では採用しない。
- **Renderer内部でGeometry ID / Material IDを廃止し、全操作をMeshに統一する。** Resource単位のCache・Registration・Reference Count・GPU Allocation等には個別IDが自然であり、Meshはそれらを組み合わせる上位Valueとして扱う。
- **Model ModuleのEngineからの移動を今回の描画成立と同時に強制する。** 稼働中のEnd-to-End経路に不要な変更範囲を追加するため保留する。

### Consequences / Implementation Boundary

```text
Application / 将来のApplication側中間層
    Model / Robot / Coordinate Tree / Model Import
        │
        │ Mesh Config → Mesh Import
        │ Mesh + Model Matrix → Draw
        ▼
Engine : Renderer Frontend
        │ MeshからResource IDを解決
        ├── Geometry ID → Geometry Registry / VBO Manager
        ├── Material ID → Material Registry
        └── Shader / Renderer Backend
```

- Renderer FrontendのAPI名に`untextured_mesh`等のMesh種別を使うことと、Engine内部でResource IDを扱うことは両立する。
- 汎用Math・Matrix演算そのものをEngineから除外する判断ではない。`model_transform_tree`等の**Model固有Semanticを持つModule**の最終配置が対象である。
- ModelのResource Reference Right返却は、Renderer Frontendが提供するMesh Release等を利用してApplication側のOwner / Pipelineが調整する。単にModel ObjectのStorageを破棄するだけでは下位Reference Rightは返却されない。
- Render Packet、Render Pass、Draw Batching等は必要に応じて追加するが、RendererがModelを知ることを前提条件にしない。

### Revisit Conditions

- Modelとは独立した汎用Spatial / Scene機構をEngine側で提供する、具体的で検証済みの需要が生じた場合。
- Mesh単位のInterfaceでは描画以外のRenderer Resource操作を過度に制約し、別の抽象境界が必要と確認された場合。
- Model Domainの所属を再編する中で、Application側の単純なOwnerだけでは寿命・共有要求を満たせなくなった場合。

### Related Decisions / Documents

- 2026-10-25「Renderer FrontendをRenderer SubsystemのOwnership Rootとし、Modelの所有をApplication / Sceneへ分離する」— Renderer Ownershipは維持し、Model概念の除外範囲をRendererからEngine全体へ拡張する。
- 2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」— ModelのEngine内配置・共有不変性は本日付の実装検証に基づくDecisionで更新する。
- `design_notes.md`
- `glce_renderer_resource_model_workplan.md`

---

## Decision: Mesh ConfigのSemantic OwnerをMesh Moduleとし、Coordinate BindingをModel Configへ分離する

**Status:** Accepted（MeshとCoordinateのSemantic分離は維持。Runtime Bindingの保持位置は2026-10-30 Decisionで更新）  
**Update (2026-10-28):** Coordinate Bindingを`render_model_config_t`（新名称`model_assembly_config_t`）に置く判断を維持する。旧`render_model_t`からCoordinate ID配列を除去し、新`model_resource_map_t`は解決済みMesh Resource参照のみを保持する。  
**Update (2026-10-30):** Mesh単体にCoordinate IDを含めない判断は維持。組立図で定義したMesh–Coordinate Bindingは、`model_resource_map_create()`時にResource Mapへコピーし、RuntimeではConfigを参照しない構成へ変更。組立図におけるBindingの定義責務と、RuntimeでそのBindingを保持する責務を区別する。  
**Date:** 2026-10-27  
**Scope:** Mesh / Configuration / Model Configuration / Coordinate Binding / Module Ownership

### Decision

1. `untextured_mesh_config_t`等、Mesh単体を構築するための`xxx_mesh_config_t`は、対応する`resources/meshes/xxx_mesh.h`で定義する。Owned StringのInitialize / Deinitialize等、当該Config自身のLifecycleを成立させる処理もMesh Moduleが担当する。
2. **Mesh ConfigからCoordinate IDを除去する。** Mesh ConfigはGeometry / Material等のResource指定、名前、Extension、相対Subdirectory等、Mesh Importに必要な情報だけを持つ。Model内の所属CoordinateやHierarchyを持たない。
3. Modelの構築入力では、Mesh配列とCoordinate ID配列を**同じIndexで対応付ける**。例えば`render_model_config_t::untextured_mesh_configs[i]`と`untextured_mesh_coordinate_ids[i]`が一つの論理的なMesh–Coordinate Bindingを構成する。
4. CoordinateのIdentity・親子関係・Local Transform、およびMeshとCoordinateの対応はModel側のSemanticとする。`xxx_mesh_t`自身にもCoordinate IDやModel Matrixを持たせない。
5. Config内のArrayは、Configが保有するCountとStorageについて明確なOwnership / Validation Contractを持つ。Mesh単体ConfigとModel全体ConfigのDeinitializeは各々のOwned Storageだけを解放する。

### Context / Change Reason

2026-10-18には、Untextured Mesh Configを含む複数のMesh Config型を一つの`render_model_config` Moduleへ集約していた。さらに以前の構想では、Mesh Value自身がCoordinate IDを保持する案もあった。

しかしMesh単位のImportをRenderer Frontendに公開すると、Coordinate IDは不要である。StandaloneなMeshをImportするだけであれば、どのModelの何番目のCoordinateへ結び付けるかは決まっていない。そこで、Meshを成立させるConfigと、Model内の配置を表すConfigを分離することにした。

### Rationale

- Standalone MeshのImportを、Model / Coordinate Treeの有無に依存せず実行できる。
- Mesh ConfigのFieldとLifecycleのSemantic Ownerが、そのMesh Typeを定義するModuleへ一致する。
- 一つのCoordinateへ複数Meshを割り当てる場合も、Model側のBindingを複数作るだけで表現できる。
- Geometry / MaterialのResource指定とModel内の空間的Identityを混在させずに済む。
- ConfigをModel固有の形式として過剰に共通化せず、異なるShader / Mesh Slice間の独立性を維持できる。

### Rejected / Deferred Alternatives

- **Mesh ConfigにCoordinate IDを保持する。** Renderer FrontendのMesh ImportがModel固有のIdentityを要求するため採用しない。
- **Mesh ValueにCoordinate IDを保持する。** Resource CompositionのValueと空間的Placementが混在するため採用しない。
- **すべてのMesh ConfigをRender Model Config Moduleが定義し続ける。** Mesh単体のSemanticとLifecycleがModel Domainへ依存するため変更する。
- **Binding専用の新たな`mesh_coordinate_binding_t`型を直ちに設ける。** 現行のIndex対応配列で表現できるため、独立型の必要性が生じるまで追加しない。

### Consequences

- `render_model_config_t`はMesh Configの配列および対応Coordinate ID配列を保有できるが、各Mesh Config型自体のSemantic Ownerにはならない。
- `render_model_config`とModel Transform Treeの最終配置は、EngineからModel概念を分離するTarget Architectureに従って後続Refactoringで再評価する。
- 2026-10-18「Render Model Configを独立Moduleに集約し、具体的なInitialize APIを設ける」のうち、**Mesh Config型とそのLifecycleも一括でModel Configへ所属させる部分を更新する**。Model Config自身のOwned Storage管理を独立させる考え方は維持する。

### Revisit Conditions

- Configが外部Asset Formatと直接対応するため、Mesh固有の値だけでは合理的に表現できない共通Descriptorが現れた場合。
- Index対応配列によるBindingが動的再構成やVariant追加によって扱いにくくなった場合。

### Related Decisions / Documents

- 2026-10-18「Render Model Configを独立Moduleに集約し、具体的なInitialize APIを設ける」
- 2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」
- `design_notes.md`

---

## Decision: Renderer FrontendをMesh Import / Release / Drawの公開境界とする

**Status:** Accepted / Untextured Meshの正常系で実装・描画確認済み（詳細なRollback / Lifetime整備は継続）  
**Date:** 2026-10-27  
**Scope:** Renderer Frontend / Mesh Import / Resource Pipeline / Registry / Reference Right / Asset Path

### Decision

1. Renderer Frontendは、Mesh ConfigとApplicationが指定するAsset Rootを入力とし、Geometry / Material等を取得した**完成済み`xxx_mesh_t`**を返すMesh Import APIを提供する。
2. Mesh ImportのOrchestrationはRenderer Frontendが担当する。内部では、既存のGeometry Pipeline・Material Pipeline・各Registry・VBO Managerを組み合わせる。個別PipelineはStatelessな短命Operationとし、長寿命Resource Ownershipを持たない。
3. 各Pipelineは必要なRegistry Resourceが登録済みなら`acquire`し、未登録ならLoad・Construct・Registerする。Resource ID・実体・Reference CountのAuthorityは引き続き各Registryが持つ。
4. Renderer FrontendはMeshに対応する**Release API**を提供し、Importで取得したGeometry / MaterialのReference Rightを返却できるようにする。Mesh Value自体のStorage解放と、Registry Reference Right返却は異なるOperationである。Mesh IDをCopyするだけではAcquireにならない。
5. Renderer FrontendのDraw APIは、Mesh Valueと解決済みModel Matrixを受け取る。FrontendはGeometry / Material IDを使って描画Resourceを解決するが、ModelのCoordinate Tree、Mesh IndexとCoordinate IDの対応、Robotの関節構造等は解釈しない。
6. ApplicationはAsset RootのLocation Policyを決定する。Mesh ConfigはそのRootに対するResource指定を保持する。Frontendは`fs_path`等を利用して必要な完成済みPathを構築し、**下位Loaderには完成済みPathを渡す**。既存のLoaderのExternal File / Format Boundaryを変更しない。

### Context / Change Reason

旧Model PipelineはGeometry / Materialを個別にImportし、その結果のIDからMeshを組み立てていた。このままではModel PipelineがRendererの内部Resource管理を知るか、Geometry / Material単位の操作を直接調整する必要があった。

そこで、Model Pipelineより下位のRenderer FrontendがMesh単位のImportを完結させる構造に変更した。Renderer Frontendはすでに各RegistryとVBO Managerを長寿命に管理するため、追加のResource ManagerやMesh Registryを設けずにこの操作を成立させられる。

### Rationale

- Model PipelineはRenderer内部のRegistry / Pipeline構成に依存しない。
- Geometry / MaterialのCache・GPU Upload・Registry Reference Countを、それぞれの既存Authorityに残せる。
- Mesh Importの成功時だけ完成したValueを公開し、中間状態をApplicationへ漏らさずに済む。
- Importと対になるReleaseにより、Resourceの実体所有と利用者が取得する参照権を区別できる。
- Registry群を集約するためだけの別Managerや、IDペアを重複CacheするだけのMesh Registryを必要としない。
- Asset Root PolicyとPath Construction Execution、LoaderのFile Parsingを分離できる。

### Considered / Rejected Alternatives

- **Model PipelineがGeometry / Material Importを個別に調整し続ける。** Renderer Resource Domainの手順がModel Domainへ漏れるため採用しない。
- **Renderer内部のRegistry PointerをModel Pipelineへ公開する。** OpaqueなFrontend Boundaryを弱めるため採用しない。
- **Mesh Registryを直ちに追加する。** Meshは少数のResource IDを組み合わせたValueであり、下位Resourceの共有・参照カウントは既存Registryが実現する。Mesh固有のIdentity / Cache / Lifetimeを管理する具体的需要はまだない。
- **すべてのGeometry / Material単位のFrontend APIを直ちに削除する。** Resource単位の利用例が残り得るため、Mesh Import成立だけを理由に機械的に廃止しない。
- **Renderer FrontendにModel Import / Model Registry機能を追加する。** RendererがModel固有情報を知ることになるため採用しない。

### Consequences / Implementation Status

```text
Application: Model Pipeline
       │ xxx_mesh_config_t, asset_root
       ▼
Renderer Frontend: xxx_mesh_import
       ├── Geometry Pipeline → Registry / VBO Manager
       └── Material Pipeline → Registry
       │
       ▼
xxx_mesh_t（Resource IDの組）
       │ + Model Matrix
       ▼
Renderer Frontend: xxx_mesh_draw
```

- 現在のUntextured Mesh経路で、Dummy Model Configから6個のMeshをImportし、取得したMeshとMatrixによるRobot描画まで正常系を確認した。
- Resource Reference Rightの**失敗時RollbackとModel終了時の全件返却**は、現行の正常系の成立と区別し、引き続き整備する。
- 同じResourceを複数Meshが利用する場合のReference Countは、実際に発生した`acquire` / `release`に対応させる。旧Decisionの「Modelごとに必ずユニークResourceにつき一参照」という最適化を、現在のMesh Import実装の必須Contractにはしない。重複排除を後で導入する場合は、Acquire / Releaseの対称性とOwnerを明示する。
- 将来Mesh全体のNamed Identity、Cache、Hot Reload等が必要になった場合にはMesh Registryを再検討できる。

### Revisit Conditions

- Mesh単位でのNamed Identityや独立Cache / Sharingが、既存Resource Registryでは表現できなくなった場合。
- Geometry / Material / Texture横断のImport / Releaseが複雑化し、Frontend内部で明確な独立Operation Moduleを持たせる価値が生じた場合。
- Asset LocationがVirtual Filesystem / Search Path等へ移行し、現在のRoot + Relative ResourceというContractが合わなくなった場合。

### Related Decisions / Documents

- 2026-10-25「Renderer FrontendをRenderer SubsystemのOwnership Rootとし、Modelの所有をApplication / Sceneへ分離する」
- 2026-10-18「Model ImportをResource Dependency解決の入口とし、Model単位のReference LifecycleをRegistry Reference Countingで管理する」— Resource取得の場所と参照単位を本Decisionで更新する。
- 2026-08-31「Asset path policyはApplicationが所有し、Loaderへ完成済みpathを渡す」
- `design_notes.md`

---

## Decision: Model Import PipelineをApplication側のStateless Operationとして構成する

**Status:** Superseded（独立Model Pipelineは2026-10-30 Decisionで廃止。Application配置・Renderer Frontend経由のMesh Importという境界は維持）  
**Update (2026-10-28):** `render_model_t`と個体用Treeを同時に構築する旧Import APIの責務を分割し、Model Pipelineは組立図からResource参照Mapを取得する処理へ整理する。個体のTransform Treeは`sample_robot_create()`が組立図から生成する。MeshのImport成功数に応じたRollbackと、Map破棄時のReference Right返却を維持する。旧API・旧Sourceの実装説明は時点を示す履歴として読む。  
**Update (2026-10-30):** 独立した`render_model_pipeline` / Model Import Pipelineは廃止。共有Runtime定義の生成とResource Right取得は`model_resource_map_create()`へ統合し、初期Transform TreeもMap生成時に構築する。RobotはMapのTreeをCloneする。下記本文は旧構成のDecision履歴として保持する。  
**Date:** 2026-10-27  
**Scope:** Application / Model Pipeline / Renderer Frontend / Configuration / Transform Tree / Ownership Transfer

### Decision

1. **Model Pipelineは当面Applicationに配置し、Renderer Frontendの公開Mesh Import APIを利用する。** Renderer内部のGeometry / Material Registry、VBO Manager、Shader、Pipelineを直接Borrowしない。Renderer FrontendそのものはModel Pipelineが呼び出す下位API Providerであり、Model PipelineをEngineのRenderer内部へ配置しない。
2. Model Pipelineは長寿命Stateを持たない**Stateless Transaction Coordinator**とし、完成したModelの永続Ownerにはならない。InputとなるModel Configに従って必要数のMesh Importを呼び、Coordinate TreeとMesh–Coordinate Bindingを構築してModel ObjectへOwnershipを移す。
3. Modelの構築入力では、Mesh Configと所属Coordinate IDを別々に保持する。Model Pipelineは各MeshのImportで得られたResource IDとModel内Coordinate IDの対応を保ったままModelを組み立てる。
4. ApplicationがAsset Rootと読み込むModelの選択を決定し、Model Pipelineへ渡す。Model Pipeline自身はShader固有のPathを組み立てず、Mesh ConfigをRenderer Frontendへ渡す。Model Configuration File Parserは現在のPipelineの必須構成要素としない。
5. 生成済みModelのOwnershipはApplication側のModel OwnerへCommitする。失敗時に途中取得したReference Rightや一時Storageを適切に返却する責務、およびModel利用終了時のReference Right返却とStorage破棄は、別々のLifecycle Operationとして整備する。
6. ApplicationとEngineの間の将来の中間層（Application Support / Framework等）は、必要なModuleを実際に分類した後で採否を決める。現在のModel Pipelineの存在だけを根拠に新Layerを先行導入しない。

### Context / Change Reason

以前の構想ではModel PipelineをEngineへ置き、Geometry / Materialを直接操作するか、Renderer Resource Managerを経由させる案を検討した。しかし、これらはいずれもModel PipelineをRenderer内部のResource構造へ結び付けるか、Modelを扱う独立Managerを増やす方向だった。

FrontendがMesh単位のImportを公開すれば、Application側のModel PipelineはRendererの内部を知らずにModelの構築手順を記述できる。ModelとRobotのSemantic OwnerをApplication側へ置く将来Targetにも一致する。

### Rationale

- EngineのModel概念への依存を増やさず、Application側でModel / Robot固有のOrchestrationを完結できる。
- Model Pipelineの入力をModel Config、Renderer Frontend、Asset Rootへ限定でき、内部Registryに対するDependencyを導入しなくて済む。
- Model Objectの生成・所有・利用・破棄を、短命Pipelineの責務と混同しない。
- 新しい中間Layerの必要性を、実動するEnd-to-End構造と実際のModule依存から判断できる。

### Rejected / Deferred Alternatives

- **Model PipelineをEngine Renderer Resourceの内部Moduleとする。** Model DomainをEngineへ持ち込むため将来Targetに反する。
- **Model Pipelineへ個別Registry・VBO Managerを渡す。** RendererのPrivate Ownership Boundaryを侵すため採用しない。
- **Config Parserを実装しないとModel Pipelineを使えない構造とする。** 外部Format読込と構築済みConfigの処理は別責務であり、Dummy ConfigでEnd-to-Endを先に検証する。
- **ApplicationとEngineの中間Layerを即座に導入する。** 実Moduleの責務分類が完了していないため保留する。

### Consequences / Current Verification

- 2026-10-27に、`sample_robot_dummy_config_loader()`がCコードから6 Mesh / 7 CoordinateのConfigを構築し、Application Model PipelineでModelを構築した後、Renderer FrontendのMesh Drawを使って静止Robotが描画できることを確認した。
- `robot_sample.glce_model`の実File Parserが完成したことを意味しない。Current SampleはDummy Configから構築している。
- `render_model_t` / `model_transform_tree_t`等の実装が現時点でEngineに置かれていても、Model PipelineをApplicationに置く判断とは矛盾しない。最終的なModel Domain移動は別のRefactoring Workとして扱う。
- Model Release、失敗時Rollback、姿勢制御、全Mesh Sliceへの横展開、正式なFile Loader等は継続課題とし、正常系の表示成功だけから完了扱いにしない。

### Revisit Conditions

- Model PipelineがApplication固有処理ではなく、複数Application間で共有すべき明確な非Renderer Domainになった場合。この場合もEngineへ戻すのではなく、Application側中間層等を候補として責務を評価する。
- Modelの生成手順・Assetの出所が増え、現在のStateless Operationの境界が不自然になった場合。

### Related Decisions / Documents

- 2026-09-12「Application↔Engineの当面の論理boundaryをapplication.h/.cとする」
- 2026-10-24「Resource統合AcquireをModel Pipelineの内部Operationとして実装し、独立W8 Resource Moduleを先行導入しない」— Frontend Mesh Import成立により、Registry直接Borrow / 統合Acquire責務の部分は本Decisionで更新する。
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`

---

## Decision: Render ModelのCoordinate Treeを姿勢計算に利用し、Meshと描画用MatrixをModel側で対応付ける

**Status:** Partially Superseded（HierarchyからWorld Matrixを求める方式とRenderer FrontendのMesh + Matrix Drawは維持。Treeの所有・描画時のBinding取得は2026-10-30 Decisionに従う）  
**Update (2026-10-28):** 2台のRobotが独立した`model_transform_tree_t`とPostureを保持して動作する構成が確認された。共有の旧`render_model_t`はResource参照集合の実体であり、Treeは`sample_robot_t`側にある。Coordinate Bindingは組立図（旧`render_model_config_t`）の情報として保持する。従来の「Model GetterがMeshとMatrixを一括して返す」説明は旧実装時点のものとし、新構成ではApplicationがMap / Config / 個体Treeを組み合わせる。  
**Update (2026-10-30):** 初期TreeはResource Mapが共有Templateとして所有し、RobotはDeep Cloneした個体Treeを所有する。RuntimeのMesh–Coordinate BindingもResource Mapへ保持させる。描画時はMapと対象RobotのTreeだけでMesh + World Matrixを組み合わせる。  
**Date:** 2026-10-27  
**Scope:** Render Model / Model Transform Tree / World Matrix / Robot Posture / Model Instance / Draw Contract

### Decision

1. **現行`render_model_t`はMesh配列、MeshとCoordinate IDの対応配列、およびModel-ownedな`model_transform_tree_t`を保持する。** Mesh自身にはModel-localなCoordinate IDを持たせず、Modelが対応関係のAuthorityとなる。
2. `model_transform_tree_t`は各CoordinateのLocal Translation / Rotationと親子関係を管理する。指定CoordinateのWorld Matrixは、Rootから当該Nodeまでの階層Transformを適切な順序で合成して得る。ModelのMesh IndexとCoordinate IDは別のIdentityであるため、Matrix取得では必ず対応配列を経由する。
3. ModelのRender Info Getterは、**Mesh IndexからMesh Valueと対応する描画用Model Matrixを返す**。Renderer Frontendには、完成したMeshとMatrixを渡してDrawを要求する。Renderer自身はModel Treeを参照せず、Matrix計算も行わない。
4. **現時点では、ModelのBase / Root側のTranslation・Rotationを変更してModel全体を配置できる構造を維持する。** 親Coordinateの変換は子孫へ伝播する。各Robotに独立したModel / Treeを用意すれば、個体ごとに別の配置・関節状態を継続的に保持できる。
5. 同じModel / Treeを一度だけ保持してBaseや関節を描画直前に変更し、複数回Drawすることも表現上は可能である。ただし、**同一Tree内で同時に独立した個体状態を永続保持することとは区別する**。後者が必要なら、個体別Treeまたは個体別Posture / Transform Stateを持つ必要がある。
6. **現時点では、共有不変Model Definitionと可変Model Instanceを強制的に分離しない。** 同じGeometry / Material Resourceは既存Registryで共有できるため、まずは構成と姿勢を保持する現在のModelを使う。多数の個体を持つことによるMesh / Coordinate情報の重複や更新効率が実際の要件となった場合に分離を再検討する。
7. Robot固有の関節名、運動制約、制御コマンド等はApplicationの`sample_robot`等が管理する。Render Model / Coordinate Treeは汎用的なTransformとMesh Bindingを扱い、Robot機種固有のSemanticを持たない。

### Context / Change Reason

2026-10-17には、非共有のModelごとにCoordinate Treeを持ち、Local Transformを変更する案を採用した。一方、2026-10-24には同一Modelを複数個体からBorrowする共有不変Definition方式へ方針を変更し、個体姿勢をApplication側に分離してからMatrixを計算する設計をTargetとした。これは多数個体の構成重複を避ける設計として成立するが、実装してみるまで必須要件は確認できていなかった。

今回のRobot試作では、既存のCoordinate TreeからWorld Matrixを求め、Render Model GetterがMeshと対応Matrixを返してRenderer Frontendへ渡す単純な経路で描画まで成立した。Root位置・回転の変更による見え方の変化も確認した。

したがって、共有不変Definitionを前提としたPosture合成経路を今回の必須Architectureとせず、**現時点の動作するModel / Tree方式を正式な当面の構造**として採用する。

### Rationale

- MeshとCoordinateの関係、およびWorld Matrixの導出を、双方の情報を持つModel Module内で完結できる。
- Renderer Frontendは単純なMesh + MatrixのDraw APIに保てる。
- 既存のPointer-based Coordinate Treeと親子Transform合成を利用でき、新たなDefinition / Instance / Packetの抽象化を先行導入せずに済む。
- 同一Geometry / Materialの実体共有は各Registryで成立し、Modelの可変状態まで共有する必要はない。
- Robotの静止描画で検証したデータ経路を維持しながら、関節操作や複数個体表示の需要を段階的に確認できる。

### Considered / Deferred Alternatives

- **`render_model_t`を共有不変Definitionとし、全Instanceの姿勢をApplicationに別保持する。** 大量Instanceでの構成共有に有利だが、現在のEnd-to-End経路の成立に必要ないため必須化しない。
- **Model MatrixをApplication側の機種固有Moduleだけで計算する。** 機種固有の関節命令はApplicationが処理するが、汎用的な階層行列の合成はModel自身で表現できる。再利用するTransform計算を機種固有Moduleへ重複させない。
- **Render Packetを導入するまで個別Mesh Drawを禁止する。** 現行FrontendのMesh + Matrix APIで描画可能なため、Packetは将来のDraw Collection / Batching等の要求から設計する。
- **Model内のWorld Matrix Cacheを直ちに持つ。** 現行Robotは6 Meshで、Cacheの必要性は未計測。実際のPerformance要求で判断する。
- **CameraのY-up座標系に合わせるためRobotのZ-up構成をModel内部で強制的に変換する。** 現在の座標系差はApplicationでのCamera / Root Transform設定で扱え、Modelの意味を変更しない。

### Consequences / Supersession

- 2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」のうち、**MeshとCoordinateのIndex対応・Tree保持は維持**し、**共有不変性を必須とする部分は更新**する。
- 2026-10-24「個体姿勢から描画Matrixへの変換はApplication固有Moduleが担当し、Render PacketをFrontendの入力境界とする」のうち、**汎用World MatrixをModel Getterが計算する現在の方式を優先**し、**Render Packet必須化は保留**する。ApplicationによるRobot固有Postureの管理は維持する。
- 前回の「非共有Model方式を却下した」判断は今回の稼働実績により見直す。将来、共有不変Definitionを実装しないと宣言するものではない。
- 旧Source上の`renderer/resources/render_model/`という配置は、現在のRenderer Draw InterfaceのTargetを示すものではない。Model Moduleは最終的にEngine外へ移すという2026-10-27の上位Boundary Decisionに従う。
- 今回確認したのは`sample_robot_dummy_config_loader()`を用いた静止Modelの正常系描画である。関節Mutation、複数Robotの同時状態管理、完全なResource Lifetime、正規Model File Loaderまでは検証完了として扱わない。

### Revisit Conditions

- 多数のRobot / Objectで同じModel構成を重複保持するCostが計測上問題になった場合。
- Modelの構成を共有したまま複数Instanceの姿勢を同時に独立保持する要件が具体化した場合。
- Animation / Physics / Collision等がCoordinate StateのAuthorityを別Domainへ移す必要を生んだ場合。
- Parent / Child階層の動的ReparentingやRender Packet最適化により、現在のModel Data Modelを変更する価値が確認された場合。

### Related Decisions / Documents

- 2026-10-17「すべてのMeshを非共有のRender Modelへ所属させ、Coordinateに描画姿勢のAuthorityを集約する」— Treeと姿勢の基本思想を再採用し、MeshにCoordinate IDを持たせる部分は採用しない。
- 2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」
- 2026-10-24「個体姿勢から描画Matrixへの変換はApplication固有Moduleが担当し、Render PacketをFrontendの入力境界とする」
- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: Modelの組立図・Resource参照Map・個体状態を概念分離し、型名とApplication内の命名を再編する

**Status:** Partially Superseded（組立図・Resource Map・個体の概念分離と型名は維持。Resource Mapの責務、ConfigのLifetime、Model Pipelineの扱いを2026-10-30 Decisionで更新）  
**Update (2026-11-13):** Sceneの独立化により`sample_robot_demo_t`は`sample_robot_t`（Scene）へ、以前の機体個体`sample_robot_t`は`sample_robot_model_t`へ改名した。以下に残る旧`sample_robot_t`という型名は2026-10-28当時の機体個体を指す。組立図・Resource Map・独立した個体状態の三者分離は維持する。

**Update (2026-10-30):** 命名と三者分離は採用したが、当初却下した「Resource Mapで初期Transform Treeを保持し、RobotへCloneする」案を再評価して採用した。さらにCoordinate BindingのRuntime用コピーをMapが保持し、ConfigをMap生成直後に破棄可能とした。独立Model Pipelineも廃止。以下の「MapはCoordinate IDを持たない」「TreeはRobotがConfigから生成する」「Configを描画時まで保持する」とする記述は2026-10-28時点の履歴であり、現行仕様ではない。  
**Update (2026-11-02):** Config / Map / Instanceの概念分離と2026-10-30更新後のLifetimeを維持。2026-11-02「Model Frameworkを製造業のAssembly概念を主軸に構成し、Scene固有の表示責務から分離する」でScene固有InstanceをFramework外へ移し、2026-11-02「AssemblyをUntextured / Textured Modelの独立Sliceに分離し、同一Model内の混在を禁止する」でModel内の通常Mesh種類とDirectoryを再定義する。過去の全Mesh種別横展開・旧Directoryは履歴として保持する。  
**Date:** 2026-10-28  
**Scope:** Application Model / Assembly Configuration / Resource Reference Right / Model Pipeline / Robot Instance / Naming / Renderer Boundary

### Decision

1. **旧`render_model_config_t`を`model_assembly_config_t`へ改名する。** この型を、必要な部品の指定、Meshごとの組付先Coordinate ID、Coordinateの親子関係・初期Transformを記述する「組立図（Assembly Configuration）」と位置付ける。`xxx_mesh_config_t`自体は従来どおりMesh Moduleが定義し、Coordinateを知らない。
2. **旧`render_model_t`を`model_resource_map_t`へ改名し、Resource参照に責務を限定する。** Mesh種別ごとのCountおよびImportで得られた`xxx_mesh_t`配列（Geometry / Material等のResource IDの組）を保持し、Importに伴って取得したResource Reference Rightを管理する。**旧`render_model_t`内の`*_mesh_coordinate_ids`配列は廃止する。** Coordinate IDとその対応関係は組立図のAuthorityとする。
3. **`model_resource_map_t`は倉庫全体のRegistryでも、Coordinate Layoutでもない。** 組立図の各Mesh Entryに対応する、解決済みResource IDの参照Mapである。現状は`mesh_configs[i]`とResource Map内の`meshes[i]`が同じIndexで対応する配列表現とし、Resource NameをKeyにした独立Map機構や新たなRegistryを追加しない。
4. **`sample_robot_t`と`model_transform_tree_t`の型名・Instanceの状態構成は維持する。** `sample_robot_t`は個体専用`model_transform_tree_t*`と機種固有Postureを所有する。組立図やResource MapへのPointerを持たせない。各Robotは他個体から独立して配置・姿勢を更新できる。
5. **共有ResourceのImportと、Robot Instance生成を独立した操作に分ける。** Model Pipelineは組立図を入力としてRenderer FrontendのMesh Import APIを使用し、解決済みResource Mapを返す。`sample_robot_create()`は組立図から個体専用のCoordinate Treeと初期Postureを構築する。Robotの生成時にAssetのImportやRegistry Reference Right取得を行わない。既存の`sample_robot_create()`が共有ResourceとRobot個体を同時生成する構成を終了する。
6. **描画の方法は維持する。** Applicationは同じIndexの組立図からCoordinate ID、Resource MapからMesh Valueを取得し、対象RobotのTransform TreeからWorld Matrixを求め、`renderer_frontend_xxx_mesh_draw()`へMesh + Matrixを渡す。Renderer FrontendはModel / Robot / Coordinate IDを解釈しない。Render Packetの導入は今回の変更条件としない。
7. **Resource Reference RightのOwnerはResource Map、個体状態のOwnerはRobot、組立図StorageのOwnerはApplicationとする。** Resource Map破棄時はRenderer Frontendを経由して取得済みのRightを返却してからBacking Storageを解放する。Mesh Import途中の失敗では、成功済みImport分をRollbackする。Robot破棄はResource MapのReleaseを伴わない。
8. **型名・責務の整理と、Moduleの物理配置変更は分離する。** Model Domainを最終的にEngine外へ置く2026-10-27のTargetは維持するが、今回のNaming Decisionだけを理由に新Layer、汎用Model Registry、汎用Instance Objectを設けない。

### Naming Map / Migration Target

| 旧名称・変数 | 新名称・変数 | 意味・変更点 |
|---|---|---|
| `render_model_config_t` | `model_assembly_config_t` | 組立図。Mesh Config / Coordinate Binding / Hierarchyを所有 |
| `render_model_t` | `model_resource_map_t` | 組立図のMesh Indexに対応した、取得済みResource参照とRightのOwner。Coordinate IDは持たない |
| `sample_robot_t` | **変更なし** | 個体固有のTransform TreeとPosture |
| `model_transform_tree_t` | **変更なし** | 個体のCoordinate HierarchyとLocal Transform / World Matrix取得 |
| `xxx_mesh_t` / `xxx_mesh_config_t` | **変更なし** | Renderer Resource参照 / Mesh単体のImport Config。Coordinateを持たない |
| `sample_robot_definition`（旧Application変数） | `sample_robot_resources` | 従来Definitionと呼んでいたものの実態は、取得済みのResource参照集合 |
| 組立図を保持するApplication変数（旧構築中Local Config等） | `sample_robot_assembly` | 設計情報を個体生成と描画時のCoordinate Bindingへ提供 |
| `sample_robot1` / `sample_robot2` | `gripper_robot` / `arm_robot`（現行Demoに即した候補） | 何番目かよりも、Demo内での各個体の役割を示す。Demo用途変更時は`robot_a` / `robot_b`等でもよい |

上記の型名と責務は採用方針とする。関数名・引数順・Loaderの外部File Format・各型の最終Directory Pathは、具体的な移行作業で既存Coding Styleと照合して確定する。以下のAPIは意図を表す概念例であり、現在の実装済みSignatureではない。

```c
model_assembly_config_load(config_filename, &sample_robot_assembly);
model_resource_map_import(&sample_robot_assembly, renderer_frontend, asset_root_path, &sample_robot_resources);
sample_robot_create(&sample_robot_assembly, &gripper_robot);
sample_robot_create(&sample_robot_assembly, &arm_robot);
```

### Context / 議論の経緯

#### 1. 複数Robotの動作確認によって、データ分離はすでに機能していると分かった

同一のMesh / Geometry / Materialを共有する二つのSample Robotについて、個体ごとに独立した`model_transform_tree_t`とPostureを保持し、異なる配置・関節姿勢で同時描画する経路が成立した。Render Modelの終了処理にはRenderer Frontendを受け取りResource Rightを返却する経路を追加し、Importerの途中失敗に対してImport成功件数を用いたRollbackも実装した。

この段階で、旧Application変数`sample_robot_definition`と`sample_robot1` / `sample_robot2`の関係、および`sample_robot_create()`が共有Resourceと最初のRobot個体を同時生成することが、利用側から読み取りにくいと判明した。機能不全ではなく、**データの分離はできているのに概念の分離が不十分**という問題だった。

#### 2. `render_model_t`の名称だけではなく、Fieldの意味を見直した

当初は、旧`render_model_t`を`model_render_resource_t`等に改名する案、MeshとCoordinate IDを一つのBinding型へ束ねる案、初期Transform Treeを追加してModel Definitionを一つのObjectにする案、Robotが共有ModelをBorrowする案などを検討した。

しかしMeshとCoordinateの関係をMesh自身へ押し込むと、**Renderer FrontendのMeshというResource単位にModel-localなCoordinate Semanticが流入する**。また、RobotがConfig / Resource Mapを常設Borrowする変更は、現行の個体状態・描画経路に不要なLifetime制約と依存を追加する。

そのため、Mesh ValueとRobot Instanceの構成は維持し、旧`render_model_t`が持つCoordinate ID配列の責務を問い直した。

#### 3. 機械製造のメタファーで、概念の所属先を確認した

機械設計・製造の対応を次のように整理した。

| 製造業における概念 | GLCEの対応 | 役割 |
|---|---|---|
| 部品番号 | `geometry_resource_name` / `material_resource_name`等のResource Name | 部品の論理的Identity |
| 部品図面データ | STL / Material Asset等 | 外部の設計・素材データ |
| 協力工場 | 各Resource Pipeline | Assetから登録可能な描画Resourceを生成 |
| 部品倉庫 | 各Resource Registry | Resource実体、Identity、Reference Countを管理 |
| 倉庫内の保管場所 | Geometry / Material等のResource ID | Registry内のRuntime識別子。永続的な部品番号ではない |
| 組立図 | Model Assembly Config | 部品指定と、部品を取り付けるCoordinate・組立構造を記述 |
| 本社の部品調達・組立工程 | Application Model Pipeline / Robot Create | Resource参照の解決と、個体ごとの構築を分担 |
| 部品の所在を示す引当・参照表 | Model Resource Map | 組立図の各Entryを解決済みResource IDへ対応付ける |
| 製造された実機 | Sample Robot Instance | 個体ごとのPosition / Posture / Transform Tree |

ここでいうResource IDは、RegistryによるRuntime Handleである。物理的な複数在庫を意味せず、Registryは既存Resourceを共有させ、必要に応じてReference Countを更新する。Resource Mapが持つのは**取得したResource Rightと、その利用に必要なIDの組**であり、倉庫全体の配置情報ではない。

機械設計の「組図／組立図」は部品の識別と組立構造を合わせて表す。GLCEでも**部品の指定・組付先Coordinate・初期Transformをすでに保持している`render_model_config_t`こそが組立図**だと確認した。したがって、旧`render_model_t`がCoordinate IDを再度保持することは、概念的な責務の重複だった。

#### 4. 不要な中間概念を増やさず、元からある分離を利用することにした

組立図（Config）からResourceを取得した後に新たな「共有Model Definition」を作るのではなく、必要な**Resource参照MapだけをImport結果として返す**。Robot Instanceは組立図から独立に生成し、Applicationが描画時にMap・組立図・Robotを組み合わせる。

これにより、旧`render_model_t`を全面廃止する必要はなく、実態に合った`model_resource_map_t`として残せる。Config / Map / Robotという三者を区別でき、既存Renderer Frontend APIも維持できる。

### Rationale

- `Config = 組立図`、`Map = 解決済みResource参照`、`Robot = 個体状態`という関係を、型名・Field・生成APIから直接読み取れる。
- Resource NameとResource IDを区別できる。設計情報には論理名、Registry利用にはRuntime IDを使い、互いのAuthorityを混同しない。
- Coordinate Bindingの正本をConfigへ置くことで、Mesh / Renderer Frontend / Resource RegistryにModel-localなCoordinate Semanticを漏らさない。
- Resource Mapは取得したReference RightのOwnerとして、Import時のRollbackと終了時のReleaseを対称的に扱える。Resource実体そのもののOwnerであるRegistryと混同しない。
- Robot個体は独立したTreeとPostureに専念し、Config / Mapへの長期Borrowを持たずに済む。
- 描画は従来のMesh + World Matrixの組合せを継続でき、Render Packet / Scene / Generic Model Instanceを導入しなくても成立する。
- Config Loader、Resource Import、Robot Createを分離することで、旧`sample_robot_create()`の複数Output / 共有Resource生成という不自然さを解消する。
- 一種類のUntextured Meshだけを根拠にPrivate Helperや共通Model Factoryを先行導入せず、Line / Point / UI等の実際の導入時に共通性を再評価できる。

### Rejected / Deferred Alternatives

- **旧`render_model_t`の名前だけを変更し、Coordinate ID配列を残す。** Resource参照Mapが組立図のCoordinate Bindingまで保持する混在が解消しない。
- **Mesh ValueまたはMesh ConfigにCoordinate IDを格納する。** Renderer FrontendがModelのCoordinateを知ることになり、Mesh単体のResource境界を崩す。
- **Mesh + Coordinateを新Binding型でResource Mapへ格納する。** 同じ混在を型で包むだけであり、Coordinate Bindingの正本をConfigへ置く方針に反する。
- **初期Transform Treeを旧`render_model_t`へ移してDefinition化し、RobotがそこからCloneする。** 現行のRobot生成・描画を成立させるために不要な共有ObjectとBorrow Contractを増やす。
- **RobotにConfig / Resource Map Pointerを保持させる。** `robot_draw(robot)`等には便利だが、個体状態とResource参照のLifetimeを結び付ける。現行描画では不要。
- **Resource Mapを廃止し、RobotごとにResource Rightを取得する。** 共有済みResource参照の管理を個体数に比例させる必要がない。
- **Model Registry / 汎用Model Instance / 新たなApplication Frameworkを先行導入する。** 具体的なOwnership / API要求がなく、現在の問題を解くためには過剰。
- **新しく外部組立図Format・Loaderを同時に確定する。** NamingとRuntime責務の整理を先行し、File Formatは別Workで検討する。

### Consequences / Migration Contract

1. 旧`render_model_config` Moduleの型・API・Header / Sourceを、新`model_assembly_config`という概念に沿って整理する。外部File Loaderが未完成であることと、組立図というC側Configの責務を区別する。
2. 旧`render_model` Moduleから`*_mesh_coordinate_ids`配列と関連Getter / Validation / Allocation / Deallocationを除去し、`model_resource_map`のResource参照・Right管理だけを残す。Mesh CountとMesh配列は維持する。
3. 旧`render_model_import()`を、組立図からResource Mapを取得するOperationとして整理する。Coordinate Tree生成・個体姿勢初期化はRobot側のConstructorへ移し、Model PipelineはstatelessなResource Import Coordinatorとして維持する。
4. `sample_robot_create()`の入力を組立図に整理し、`sample_robot_clone()`は既存個体の状態複製として区別する。Robot InstanceのField・Posture更新・配置変更の基本設計は維持する。
5. Applicationの旧`sample_robot_definition`を`sample_robot_resources`へ、共有組立図を`sample_robot_assembly`へ、各Robot変数を用途を表す名称へ整理する。描画時はConfig・Map・対象RobotをApplication側で組み合わせる。
6. Resource Mapの配列EntryとConfigのMesh EntryのIndex・Count・順序が対応することをContractとし、取り違えたConfig / Mapの組合せを前提にDrawしない。Map存続・描画中は対応する組立図のBindingを維持する。将来互換性検証の仕組みが必要になった場合は実例から設計する。
7. Resource Mapで同一Geometry / Material IDが複数回現れても、取得済みのResource Reference RightごとにReleaseする。Entry数とRegistry上のDistinct Resource数を同一視しない。途中失敗時は成功済みImport件数を追跡してRollbackし、通常のModel Destroy / Unload APIを二重化しない。
8. 破棄順序はApplicationが保証し、個体Robotの終了後にResource MapがRenderer Frontend経由でReference Rightを返却し、その後Renderer Frontendを終了する。組立図は個体生成や描画で必要な期間保持する。RobotはResource Mapを直接Own / Borrowしない。
9. 旧名称・旧Fieldを用いた過去Decisionは、当時の設計判断と変遷を復元するために本文を保持する。**2026-10-28以降の現在のTargetを判断するときは本Decisionを優先**する。過去の名称を一律に機械置換して歴史を改変しない。

### Supersession / Related Decisions

- **2026-10-18「Render Model Configを独立Moduleに集約し、具体的なInitialize APIを設ける」:** Configの独立Owned Lifecycleは維持。`render_model_config_t`という名称を`model_assembly_config_t`へ更新する。
- **2026-10-18「Model ImportをResource Dependency解決の入口とし、Model単位のReference LifecycleをRegistry Reference Countingで管理する」:** Registry Reference CountingとRight取得・返却は維持。権利集合のOwnerを`model_resource_map_t`へ明確化する。
- **2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」:** MeshがCoordinateを持たない原則と共有Resource利用は維持。Coordinate Bindingを旧`render_model_t`からConfigへ移す。
- **2026-10-24「共有描画設計情報を`render_model_definition_t`と呼び、Model RegistryをIdentity / Ownership / const Borrowの境界とする」:** 2026-10-25時点で撤回済みのDefinition / Registry構想を再導入しない。
- **2026-10-25「Renderer FrontendをRenderer SubsystemのOwnership Rootとし、Modelの所有をApplication / Sceneへ分離する」:** Frontend / Registry / BackendのOwnershipを維持。旧`render_model_t`の型名・Field責務を更新する。
- **2026-10-27「Application–Engine間の描画InterfaceをMesh単位とし、Model概念をEngine全体から分離する」:** Engine境界は維持。Model側の具体的な組立図 / Resource Map / Instanceの分類を追加する。
- **2026-10-27「Mesh ConfigのSemantic OwnerをMesh Moduleとし、Coordinate BindingをModel Configへ分離する」:** 本Decisionと整合。Coordinate BindingのAuthorityがConfigにあることを明確にする。
- **2026-10-27「Model Import PipelineをApplication側のStateless Operationとして構成する」:** Application配置とFrontend経由のMesh Importを維持。ImporterのOutputをResource Mapへ限定し、Tree生成をRobotへ移す。
- **2026-10-27「Render ModelのCoordinate Treeを姿勢計算に利用し、Meshと描画用MatrixをModel側で対応付ける」:** 汎用World Matrix計算・Mesh + Matrix Drawは維持。個体TreeはRobotが保持し、Coordinate IDは組立図から取得する現在の構造を採用する。

### Revisit Conditions

- 複数種類のAssembly / RobotでConfigとResource MapのIndex対応だけでは正しい組合せを安全に保証できなくなった場合。
- Line / Point / UI等のMesh Slice追加で、Resource MapのImport / Rollback責務に明確な共通化や独立Helperの需要が生じた場合。
- Resource NameとResource IDの対応に永続的な別Identity / Version / Hot Reload等が必要となった場合。
- 描画時のConfig / Map / Robotの3者指定が、具体的なApplication規模・性能・安全性要求で問題になった場合。
- Scene / Render Packet / Animation / Physics等の導入によって、World MatrixのAuthorityや個体Lifetime Contractを再検討する必要が生じた場合。

### Related Documents

- `design_notes.md`
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`

---

## Decision: Model Assembly Configを「組立図」、Resource Mapを「製造準備済みの共有定義」、Robotを「個別の実機」とする

**Status:** Accepted / Partially Superseded（Config / Map / Instanceの三者分離とLifecycleは維持。全Mesh種別への横展開・Directory構成は2026-11-02 Decisionで更新）  
**Update (2026-11-13):** このDecisionで機体個体を指した`sample_robot_t` / `sample_robot_create()`は、Scene独立化後の実装ではそれぞれ`sample_robot_model_t` / `sample_robot_model_create()`に改名した。現行`sample_robot_t`はSample Robot Sceneであり、複数の機体個体、共有Resource Map、Camera、Light、Render Packet等を所有する。三段階のModel Lifecycle自体は維持する。

**Update (2026-11-02):** Config / Map / Instanceの三者分離、Resource Reference Right、Config早期破棄、初期Tree Template / 個体Clone等は維持。2026-11-02「Model Frameworkを製造業のAssembly概念を主軸に構成し、Scene固有の表示責務から分離する」および2026-11-02「AssemblyをUntextured / Textured Modelの独立Sliceに分離し、同一Model内の混在を禁止する」で、ModelをUntextured / Texturedの独立Sliceに分離し、通常Line / Point / UI等のModel所属を撤回し、機種固有InstanceをScene側へ配置するTargetへ更新。既存の実装済みUntextured経路は移行まで維持する。  
**Date:** 2026-10-30  
**Scope:** Application Model / Assembly Configuration / Model Resource Map / Transform Tree Template / Instance Lifecycle / Ownership / Renderer Boundary

### Decision

1. GLCEのModel Domainは、**組立図（`model_assembly_config_t`）→ 製造準備済みの共有Runtime定義（`model_resource_map_t`）→ 個別の実機（`sample_robot_t`）**という3段階を基本構造とする。3段階は単なる呼出し順ではなく、それぞれ異なる責務・Owner・Lifetimeを持つ。
2. `model_assembly_config_t`は、MeshごとのAsset / Resource指定、MeshとCoordinate IDのBinding、Coordinate ID・Parent ID・初期Translation / Rotationを記述する**組立図**である。設計情報を所有するが、Renderer Registry上のResource Rightや可変の個体姿勢は所有しない。
3. `model_resource_map_t`は、組立図を用いてRenderer Frontend経由で取得した型別`xxx_mesh_t`、そのResource Reference Right、**型別Mesh–Coordinate IDのRuntime用コピー**、および**初期`model_transform_tree_t`**を所有する。完成後はConfigをBorrowせず、Runtimeの描画と個体生成に必要な情報を自身のLifetime内に保持する。
4. Resource Mapが所有する初期Transform Treeは、**個体生成用の読み取り専用Template**とする。これは全Robotで共有して直接MutationするTreeではない。Resource Map内部のTreeは外部へMutable Pointerとして公開せず、`model_resource_map_transform_tree_clone()`で独立したTreeを生成する。
5. `sample_robot_create(resource_map, &robot)`は、Resource MapのTemplateをDeep Cloneして個体専用Transform Treeを取得し、Robot固有のPostureを保持する。RobotはResource MapやAssembly Configを恒久的にBorrow / Ownしない。Robotを二台生成してもResource Importは個体ごとに繰り返さない。
6. `model_resource_map_create()`が成功した時点で、Assembly Configの内容からRuntimeで必要な情報への移行は完了する。**Configはその直後に`model_assembly_config_destroy()`で破棄でき、Robotの生成・配置・姿勢変更・描画にConfigを保持する必要はない。**
7. 旧`render_model_pipeline` / 独立Model Import Pipelineは廃止し、その責務を`model_resource_map_create()`へ集約する。AssetのImportは引き続きRenderer FrontendのMesh Import APIへ委譲し、Coordinate Treeの組立はResource Map側のPrivate処理とする。Renderer内部のRegistry / Shader / VBO等をModel Domainから直接操作しない。
8. 描画時は、Resource Mapの同一Mesh IndexからMesh ValueとCoordinate IDを取得し、対象RobotのTransform TreeからWorld Matrixを計算して、Renderer Frontendへ**Mesh + Matrix**を渡す。Renderer FrontendはModel / Robot / Coordinate ID / Hierarchyを認識しない。Render Packet等の新しい抽象化を今回の成立条件としない。
9. Mesh–Coordinate Bindingは引き続き**Line / Point / UI / Untextured等のMesh種別ごとのParallel Array**で表現する。Mesh種別を横断した単一Index空間、新しいBinding Entry型、汎用Model Registry等は導入しない。Mesh自体にCoordinate IDを持たせない判断は維持する。
10. `model_assembly_config_t`の型定義は公開された非opaqueのままとするが、Config本体とOwned ArrayのLifetime管理はModuleに統一し、`model_assembly_config_create()` / `model_assembly_config_destroy()`を用いる。`create` / `destroy`の選択はOpaque性ではなく、**本体Backing Storageを含むOwnership**に基づく。Dummy Loader等のProducerは完成済みConfigへのPointerをDouble Pointer Outputで渡す。

### 製造・機械組立のメタファー

このArchitectureは、**設計図面を完成品と混同せず、部品の物理保管と組立準備、製造された実機の現在状態も区別する**ため、機械製造の流れに対応させて説明する。

| 製造・機械設計の概念 | GLCEの対応 | 責務と注意点 |
|---|---|---|
| 部品番号 | Geometry / Material Resource Name | Asset / Resourceの論理的Identity。Registry内のRuntime IDとは区別する |
| 部品図面・素材データ | STL、Material Configuration等 | Resource生成のための元データ |
| 協力工場・部品加工工程 | Geometry / Material等のResource Pipeline | Loader / Conversion / Registrationを介して描画用Resourceを用意する |
| 部品倉庫 | Renderer側のResource Registry | Geometry / Material等の実体・Identity・Reference CountのAuthority |
| 倉庫内の棚番・引当ID | Registryが発行したResource ID | RuntimeでResourceを参照する識別子であり、物理在庫数を示すものではない |
| **組立図・部品表** | **`model_assembly_config_t`** | 必要な部品、組付先、親子関係、基準となる初期姿勢を指示する |
| **製造準備済みの部品引当表＋組立基準マスター** | **`model_resource_map_t`** | 調達済みResourceの参照権とID、Mesh–Coordinate対応、個体生成用の初期Treeを共有保持する |
| 組立基準マスターから個体へ複製する工程 | `model_resource_map_transform_tree_clone()` | 親子関係と初期Local Transformを個体専用StorageへDeep Cloneする |
| **製造された実機** | **`sample_robot_t`** | 自身のTransform Treeと関節Postureを独立して保持し、別の個体と異なる姿勢を取る |
| 完成した実機を所定の場所へ設置する | `sample_robot_placement_set()` | 個体TreeのBase Transformを変更する。共有Templateは変更しない |
| 実機の関節を動かす | `sample_robot_posture_update()` | 個体固有の関節SemanticからLocal Transformを更新する |
| 実機をカメラに映す | ApplicationによるMesh・World Matrixの取得とRenderer Frontend Draw | 個体Treeで姿勢を計算し、部品の描画Resourceを共有して使用する |

この比喩での`model_resource_map_t`は「別途製造された実機」を意味しない。**部品はRegistryに保管されたまま、Resource Mapはその利用権を管理し、組立基準マスターを保持する。** Robot個体へコピーするのは主としてTransform Treeの状態・階層であり、Geometry / Material Resourceの実体ではない。

また、組立図（Config）と製造準備済み共有定義（Map）に同じMesh–Coordinate IDが存在しても、これは二つの独立したSemantic Authorityを新設したことではない。**Configは定義元、MapはそのConfigから生成したRuntime用の確定済みCopy**である。Map生成完了後はConfigのLifetimeに依存しない。

### Lifetime / Ownership / Call Flow

現在の利用形を概念的に示す。

```c
model_assembly_config_t* config = NULL;
model_resource_map_t* resource_map = NULL;
sample_robot_t* robot1 = NULL;
sample_robot_t* robot2 = NULL;

sample_robot_dummy_config_loader(&config);
model_resource_map_create(renderer_frontend, config, asset_root, &resource_map);
model_assembly_config_destroy(&config);

sample_robot_create(resource_map, &robot1);
sample_robot_create(resource_map, &robot2);

// robot1 / robot2はそれぞれ独立したTransform Treeを持つ。
// Draw時はResource MapのMesh / Coordinate IDと個体Treeを組み合わせる。

sample_robot_destroy(&robot2);
sample_robot_destroy(&robot1);
model_resource_map_destroy(renderer_frontend, &resource_map);
```

上記は**Ownershipと順序を説明する概念例**であり、Result確認とFailure時Cleanupは省略している。実際のSourceでは、各Resultに応じたRollback / Fail-stopを実施する。

```text
Application（Owner / Orchestrator）
│
├── Assembly Config  [短命・構築時のみ]
│      └── Mesh Config / Coordinate定義 / Binding
│             │ borrow during create
│             ▼
├── Resource Map     [共有・Robot群の利用中に存続]
│      ├── Mesh Value + Registry Reference Right
│      ├── Mesh Index ↔ Coordinate ID
│      └── Initial Transform Tree（Template）
│             │ Deep Clone（Robotごと）
│             ├─────────► Robot 1: mutable Transform Tree + Posture
│             └─────────► Robot 2: mutable Transform Tree + Posture
│
└── Renderer Frontend [Mapが持つRightのRelease先 / Draw提供者]
       └── Registries: actual Geometry / Material Resource authority
```

Owner / Lifetimeの区別は以下のとおり。

- **Assembly Config:** Config本体、Coordinate Config Array、Mesh Config Array、Mesh–Coordinate ID Array、および各Configが所有するNested Resourceを管理する。`create()`成功時にCaller側のArray Ownershipを取得し、`destroy()`で返却／解放する。Mapへの変換はConfigを消費するOwnership Moveではなく、構築中のRead-only Borrowである。
- **Resource Map:** ImportしたMesh Valueに対応するRegistry Reference Right、Runtime Binding配列、初期Transform Tree、および自分のBacking Storageを管理する。Shared Resource実体そのものはRegistryが所有する。
- **Robot:** Deep Cloneした個体専用Transform Treeと機種固有Postureを管理する。Config / Resource MapのPointerを永続保持しない。
- **Application:** 作成順序と各OwnerのLifetimeを管理する。Robotを先に破棄し、Mapに残るReference RightをRenderer Frontendへ返却した後、Renderer Frontendを終了する。

Clone完了後の個体Treeは、Resource MapのTreeとは独立して有効である。一方、**RobotのTreeが生存していることと、そのRobotを継続して描画できることは別の問題**であり、描画のためにはMapと対応するRegistry Resource Rightが生存していなければならない。

### Context / Change Reason

#### 1. 責務分離はできても、ConfigのLifetimeがRuntimeへ残った

2026-10-28のDecisionでは、旧`render_model_config_t`を組立図、旧`render_model_t`をResource参照Map、`sample_robot_t`を個体として分離した。その時点ではCoordinate BindingをConfigだけに置き、Transform TreeもRobot Create時にConfigから構築する方針だった。

この方式では、Configは組立図であるにもかかわらず、**個体生成や描画のたびにRuntimeで参照される**。Resource MapはConfigから独立した寿命を持ちにくく、描画側でもConfig / Map / Robotの3者を同時に扱う必要があった。

組立図とRuntime定義の責務を分離したはずが、組立図を使い続けなければならない点が残っていた。

#### 2. 当初却下した初期Transform Treeの保持案を再評価した

前回は、Mapに初期Treeを持たせると共有DefinitionやBorrow Contractを増やすと考え、TreeをRobot側でConfigから生成する方針を採用した。

しかし、**初期TreeをMapが独占所有し、RobotにはMutable BorrowではなくDeep Cloneを渡す**のであれば、Configへの長期依存も、Robot間のMutable State Sharingも生じない。

むしろMapが、複数の同型Robotを生成するための確定済みTemplateを一つ保持し、個体は各自のTreeを持つ方が、製造準備情報と実機の違いを素直に表現できる。

#### 3. Coordinate BindingをRuntime側へコピーする理由

TreeだけをMapへ移しても、各MeshがどのCoordinateに属するかを描画時に取り出せなければ、Configを破棄できない。

そこでMesh–Coordinate BindingもModel Resource Mapへコピーする。MeshとCoordinate IDの組合せは引き続きModel Domainの情報であり、Renderer FrontendのMeshやRegistryへ入れない。

ConfigとMapの両方に同じ情報を保持する期間はMap構築中の短時間だけであり、Map構築完了後はConfigを破棄できる。このコピーは、**異なるLifetimeの境界をまたぐために必要な情報の固定化**である。

#### 4. Model Pipelineが不要になった

Renderer FrontendがMesh Importという下位の責務を提供し、Resource MapがImport結果と初期Treeを所有することが決まると、**独立したModel Pipelineにしか所属できない責務が残らなくなった**。

そのため、`render_model_pipeline`を別Moduleとして残すのではなく、Mapの`create()`内部へImportの調整・Binding Copy・Tree構築を集約した。中間Moduleを維持することを目的にしない。

#### 5. Config本体のLifetimeをModuleへ集約した

当初の`model_assembly_config_t`は非opaqueで、Callerが本体をStack上に置き、Owned Arrayだけを`initialize()` / `deinitialize()`で管理していた。そのためConfig本体のStorage Ownerと配列Ownerが分かれていた。

今回、Config本体も含むLifetimeを一つのModuleに閉じ、`create()` / `destroy()`へ変更した。**非opaqueかどうかはStorage Ownershipの決定要因ではない**。Dummy Loaderも`model_assembly_config_t**`で完成済みConfigを返す構成へ揃えた。

### Rationale

- **利用側のコードが製造工程の順序と一致する。** 組立図を作る、共有Runtime定義を準備する、組立図を片付ける、必要な数だけ個体を作る、という流れに沿う。
- **Lifecycle Dependencyを減らせる。** Configと個体の間に長期Borrowを残さず、Robotが参照するのはCreate中のMapだけでよい。
- **Resource Sharingを明確にできる。** 一つのMapから複数Robotを生成できる一方、Resource Registryの実体と個体Transform Stateを混同しない。
- **Mutable Stateを個体へ局所化できる。** MapのTemplateを変更せず、Robotそれぞれの姿勢・配置を独立させる。
- **Renderer Boundaryを維持できる。** RendererはMesh + Matrixだけを描画し、Modelの組立やRobotの機種固有Semanticを持たない。
- **不要なArchitectureを減らせる。** 独立Pipeline、新たなDefinition型・Registry・Binding型を設けなくても現在のOperationを成立させられる。
- **RollbackのOwnershipを追いやすい。** Map構築中のTemporaryと完成したMapを区別し、成功したImportだけをRollbackする。

### Rejected / Revisited / Deferred Alternatives

- **10月28日の「ConfigにBindingを残し、描画まで保持する」方式。** ConfigにRuntime利用上のLifetimeを要求するため変更した。組立図がBindingの定義元であることは維持する。
- **10月28日の「初期TreeをMapに持たせない」方式。** 共有Mutable Stateや長期Borrowの懸念を、MapがTemplateを所有しCloneを返す構造で解消できると分かったため変更した。
- **Model Import Pipelineを独立Moduleとして残す。** Renderer Importを再実装せず、Map Createの主責務と重なるため採用しない。
- **RobotごとにResourceを再Import / Acquireする。** 個体数に応じて同じResource参照権の管理を重複させる必要がない。
- **Mesh Value / Mesh ConfigへCoordinate IDを格納する。** Model-localな空間配置をRenderer Resource側へ漏らすため採用しない。
- **全Mesh種別のCoordinate IDを一つの配列へ統合する。** SliceごとのIndex対応をOffsetや全体順序で間接化する必要が生じる。現在は型別配列を維持する。
- **MeshとCoordinate IDを新Entry型へまとめる。** 両者の対応を値として表現できるが、現在のParallel Arrayで十分であり、各Sliceに新しい型・Getter・Lifecycleを導入する利益が小さい。
- **汎用Model Registry / Scene / Render Packet / Binding Registryを追加する。** 必要となる具体的なOwnership / Runtime要求がないため先行導入しない。
- **`model_assembly_config_t`をOpaque化しなければ`create`を使えないとする。** Representation VisibilityとBacking Storage Ownershipは別概念なので採用しない。
- **`model_resource_map_create()`の重要処理を細かいPrivate Helperへ抽出する。** Allocation・Release等はCreate / DestroyのOwnership追跡とRollback判断の中心であり、現段階では抽出効果よりFlowの可視性を優先する。

### Validation / Rollbackに関する今回のScope

このDecisionはProject-wideなValidation Policyを変更しない。詳細は`validation_policy.md`を正本とし、ここではModel Domain固有の採用範囲だけ記録する。

- Assembly ConfigのCanonical Validationでは、既存の構造検証に加え、**Coordinate IDの一意性とParent Coordinate IDの存在**を確認する。Parent IDの`0`は仮想Root参照として許容する。
- **Rootからの到達可能性とTree構築の成否**は`transform_tree_create_from_config()`が扱い、Assembly Config Validatorへ同じBFSを二重実装しない。Mesh Coordinate ID参照先の網羅的探索検証も今回は追加しない。
- `model_coordinate_config_initialize()`は角度を`0〜360°`へ制限しない。負角度や360度超の値はTransform表現として許す。FiniteをInitializerへ一律に再確認することは要求せず、既存のTrust / Validator Responsibilityを維持する。
- 現行Memory APIに存在しない**Allocation範囲の照会・検証能力**を、Model Validatorのためだけに追加しない。Memory Domainの改造は別Workとする。
- `model_resource_map_create()`のRecoverable Failure時には、**Import成功件数に基づくReference Rightの返却と、Temporary StorageのRollback**を扱う。完成済みMapのDestroyを部分構築中のTemporary Cleanupとして使用しない。`DATA_CORRUPTED`検出後のFail-stopは既存Policyに従う。
- `sample_robot_posture_update()`の部分Mutationに対する包括的なPreflight / Rollbackは要求しない。機種固有Coordinate IDの指定はApplication側の責務とし、汎用Engine Domainと同等の複雑な防護をApplicationに強制しない。これは**Application全体のMutationに対してRollbackを不要とする一般規則ではない**。
- `void` Destroy APIからの失敗伝播問題は今回のModel Workでは扱わない。Lifecycle / Error Handlingの横断的変更に発展するため、別の必要性が生じた時点で再検討する。
- Line / Point / UI等のMesh Import / Releaseの未移行箇所は、本Decisionによって実装完了とは扱わない。

### Consequences / Implementation Status

- Model Domainは`application/model/`に配置し、`model_assembly_config`、`model_resource_map`、`model_transform_tree`、機種固有の`sample_robot`に責務を分ける。
- `model_assembly_config_create()` / `destroy()`が組立図のBacking Storage Lifecycleを管理し、Dummy Loader等は`model_assembly_config_t**`へ完成済みConfigを返す。
- `model_resource_map_create()`が共有定義のBuild Boundaryとなり、Resource Import、Binding Copy、初期Tree構築を行う。
- `model_resource_map_transform_tree_clone()`はMap内TemplateのMutable Pointerを公開せず、個体専用Treeを返すAPIとして維持する。
- ApplicationはConfigをMap生成後に破棄し、MapとRobotを独立したLifetimeで管理する。
- 描画はMapからMesh ValueとCoordinate IDを取得し、Robot TreeのWorld Matrixを使用してFrontendへ渡す。旧`render_model_pipeline`の独立Moduleは不要となる。
- 2026-10-30時点のSourceでは、Untextured MeshとSample Robotで主要な利用経路が具体化している。他のMesh種別、正式な`.glce_model` Loader、`model_resource_map_is_valid()`の本格整備、失敗注入を含む検証等は完成済みと主張しない。
- 過去Decisionの本文は、その時点でなぜ別案を採用したかを追跡できるよう保持する。**2026-10-30時点のCurrent Architectureを判断する場合は、本Decisionを優先する。**

### Supersession / Related Decisions

- **2026-10-28「Modelの組立図・Resource参照Map・個体状態を概念分離し、型名とApplication内の命名を再編する」:** 組立図・Map・個体の分類と型名は維持。MapへのCoordinate Binding Copy、初期Tree Templateの所有、Configの早期破棄を採用して旧Field / Lifetimeの判断を更新する。
- **2026-10-27「Model Import PipelineをApplication側のStateless Operationとして構成する」:** Application配置・Frontend Mesh Import利用の方針は維持。独立Pipelineは廃止し、Map Createへ責務を集約する。
- **2026-10-27「Render ModelのCoordinate Treeを姿勢計算に利用し、Meshと描画用MatrixをModel側で対応付ける」:** HierarchyからWorld Matrixを求める考え方とFrontend Mesh + Matrix Drawを維持。Treeの所有とRuntime Binding取得元を更新する。
- **2026-10-27「Mesh ConfigのSemantic OwnerをMesh Moduleとし、Coordinate BindingをModel Configへ分離する」:** Mesh自身にCoordinateを持たせない判断を維持。BindingのSourceはConfig、Runtime CopyのOwnerはMapとする。
- **2026-10-24「Render Modelを共有可能な不変の描画設計情報とし、MeshとCoordinateの関連付けをModel内で管理する」:** 同一Resourceの共有という方向は維持。ただし新しい共有Objectは旧`render_model_t`そのものではなく、Reference Rightと生成Templateを持つ`model_resource_map_t`である。
- **2026-10-18「Render Model Configを独立Moduleに集約し、具体的なInitialize APIを設ける」:** Configの独立責務は維持し、Storage Ownershipの統合に伴って`initialize / deinitialize`から`create / destroy`へ更新する。
- **2026-10-27「Application–Engine間の描画InterfaceをMesh単位とし、Model概念をEngine全体から分離する」:** Model DomainのApplication配置とRenderer FrontendのMesh Draw Boundaryを維持する。

### Revisit Conditions

- Model ConfigがLoad / Parseした後も長期間変更・再利用される要件が現れ、Runtime側とConfig側のLifetime関係を再設計する必要が生じた場合。
- 同型個体の大量生成、Animation、Physics、Dynamic Reparenting等により、初期TreeのClone方式や可変個体StateのStorage Modelが実測上または意味上不適切になった場合。
- Mesh種別増加・動的Binding変更により、型別Parallel Arrayの管理費用が明確になった場合。
- Asset Hot Reload、Runtime Resource Swap、Scene / Model Registry等の要件により、Resource Mapを静的な共有Runtime定義として扱えなくなった場合。
- Resource Import / Rollbackが複数Mesh Sliceへ広がり、実際の重複から独立Operation Module等を作る利益が明確になった場合。
- Application固有Model Domainの利用者が増え、`sample_robot`以外にも共有する必要のある具体的API Boundaryが成立した場合。

### Related Documents

- `design_notes.md`
- `validation_policy.md`
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
---

## Decision: Line MeshのColorをMesh単位からVertex単位へ移動し、大規模Voxel Grid描画に対応する

**Status:** Accepted / Partially Superseded（Line Vertex Colorの判断は維持。Model内の通常Line Mesh Collection保持のみ2026-11-02 Decisionで変更）  
**Update (2026-11-02):** Line MeshのVertex Color / Shader設計は維持。一方、当時記載したModel Assembly Config内の「通常Line Mesh Collectionを維持する」方針は2026-11-02「AssemblyをUntextured / Textured Modelの独立Sliceに分離し、同一Model内の混在を禁止する」で更新し、通常Line / PointをScene側Standaloneとする。Model由来Debug AABBは引き続きLine Meshを利用する。  
**Date:** 2026-10-31  
**Scope:** Renderer / Line Mesh / Vertex Format / Shader / Draw Call / Data Visualization

### Decision

Line MeshのColorを`line_mesh_t`単位のUniform Colorから、`line_vertex_t`が保持するVertex Colorへ変更する。

変更後の基本的なデータ表現は以下とする。

```c
typedef struct line_vertex {
    vec3f_t position;
    vec4u8_t color;
} line_vertex_t;

typedef struct line_mesh {
    uint16_t geometry_id;
} line_mesh_t;
```

Line ShaderはColorをVertex Attributeとして受け取り、Fragment Shaderへ渡す。従来のMesh単位Color Uniformを標準の描画色指定経路としては使用しない。

Line Geometryは、異なるColorを持つ線分を一つのGeometryに格納できるものとする。同じ色の線分は両端のVertexへ同じColorを指定する。

この変更を理由としてLine専用Material Registryは新設しない。ColorはLine Geometryを構成するVertex Dataの一部として管理する。

### Context

今回の直接の実装対象は、Robot ModelのLocal AABBをLine MeshによってDebug Visualization表示することである。この用途だけなら、すべてのAABBを共通色で描画し、既存のMesh単位Color Uniformを維持することも可能である。

しかしGLCEでは将来的に、点群データからVoxel Gridを生成し、各VoxelのWireframeをLine Mesh Shaderで描画する用途を想定している。点群に由来するColorをVoxelごとに反映する場合、Voxel間で異なるColorが必要になる。

従来のLine Meshは`line_mesh_t`が一つのColorを保持し、Draw時にShader Uniformへ設定する方式である。この構造では、一度のDraw Callで一つのColorしか指定できない。そのため、異なるColorの線分を同時に扱うには、少なくともColorごとに描画を分ける必要がある。

Voxel Gridの規模やColorの種類が増えると、Colorの違いだけを理由としてMeshの分割数とDraw Callが増大する。例えばVoxelごとに固有色を持つ場合、単純な実装ではVoxel数に近い数の描画単位が生じ得る。これは将来の大規模点群可視化に対して望ましくない。

ColorをVertex Attributeとすれば、異なるColorを一つのVertex Buffer / Geometryへ格納し、まとめて描画できる。**Colorの違いがDraw Callを分割する必須条件ではなくなる**ことが、今回の変更の主要目的である。

### Rationale

- 点群由来のColorをVoxel Grid内の多数の線分へ与えても、Color単位でMeshを分割せずに済む。
- 大量の線分を単一または少数のGeometryへまとめることができ、Colorの違いに起因するDraw Call増加を抑えられる。
- Colorを各Vertexと同じGeometry Storageに保持するため、PositionとColorの対応を同じVertex Indexで表現できる。
- AABB、座標補助線、将来のVoxel Grid等、生成元や用途が異なるLine Geometryを同じVertex / Shaderモデルで描画できる。
- Line MeshのResource参照表現をGeometry ID中心に単純化でき、Line専用Material Registryの追加を必要としない。

### Rejected Alternatives

- **Mesh単位のColor Uniformを維持する。**
  - 単色のAABB表示には十分だが、異なるColorを持つ多数のVoxelを表示するにはColorごとの描画分割が必要になる。現在の小規模Debug表示だけを基準に、将来のLine描画の制約を固定しない。
- **ColorごとにLine Mesh / Geometryを生成する。**
  - 大規模Voxel GridではMeshの個数とDraw Callの増加につながり得るため、基本方針としない。
- **Line専用Material Registryを導入してColorを管理する。**
  - Colorが各線分・各Vertexに結び付く用途では、Material IDで描画単位を分割する構造を必要とし、今回解消したい制約を残す。

### Consequences / Implementation Scope

- `line_vertex_t`へ`color`を追加し、Line GeometryがPositionとColorを一体として保持・転送するようにする。
- `line_mesh_t`からMesh単位の`color`を削除する。既存の`line_mesh_config_t.line_color`等、旧Colorの入力経路は実装変更時に新しいVertex Colorの生成責務に合わせて整理する。
- Line ShaderのVertex Input、VAO Attribute Configuration、GLSL、および既存のDraw Call Siteを新しいVertex Formatへ整合させる。
- VertexごとにColorを保持するため、従来のPosition-only Line VertexよりCPU / GPU上のVertex Data量は増加する。このStorage Costを受け入れ、Colorに起因する描画分割の削減を優先する。
- 異なる色のInstanceを同じGeometryで描画することは今回の要求に含めない。RobotのDebug AABBは全Instanceで共通Colorとし、同一のAABB Geometryを共有する。
- `model_assembly_config_t`の通常Line Mesh Collectionは維持する。Debug Visualization用AABBの自動生成・共有・表示Policyは別の設計論点であり、このColor DecisionだけでModel ConfigやResource Mapの最終構造を確定しない。
- Colorを含むGeometryの再生成・更新が必要になった場合には、Registry上のResource Identityと更新・共有のContractを考慮する。
- **Implementation Update (2026-11-01):** `line_vertex_t`のVertex Color、Line ShaderのVertex Attribute、Line Meshの描画経路を整備し、Sample RobotのDebug AABB表示で動作を確認した。Voxel Grid本体の生成、Draw Batchingや大規模描画性能の検証は未実施である。

### Revisit Conditions

- 実測によりVertex ColorのStorage / Bandwidth Costが支配的となり、別のColor EncodingやBuffer Layoutが必要になった場合。
- Mesh単位のTint / Highlight等、共有GeometryのVertex Colorを変えずにInstanceごとの色変更を行う具体的な要求が生じた場合。
- 大規模Voxel GridにおけるDraw Call、Geometry分割、Streaming / Cullingの実測から、Line描画の別のBatching方式が必要になった場合。

### Related Documents

- `design_notes.md`
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `glce/include/engine/core/geometry_primitive/vertex.h`
- `glce/include/engine/systems/renderer/resources/meshes/line_mesh.h`

---

## Decision: Debug AABBをModel Resource Mapで自動生成・所有し、Robot個体間で共有する

> **Follow-up (2026-12-29):** 2026-12-29のAABB可視化Decisionにより、Mesh単位のDebug AABB生成・命名はRenderer Frontendへ移管する方向となった。既存Model Resource Mapの移行・共有契約の具体化は後続のModel Framework再設計で扱う。

**Status:** Accepted（Untextured Mesh / Sample Robotで実装し、描画動作を確認済み）  
**Update (2026-11-02):** Untextured Model由来のDebug AABBは派生診断用Line Resourceとして本DecisionのOwnershipを維持。2026-11-02「AssemblyをUntextured / Textured Modelの独立Sliceに分離し、同一Model内の混在を禁止する」の「同一Model内のUntextured / Textured通常Geometry混在禁止」はDebug AABBに適用しない。新Directoryへの移動は後続実装で対応する。  
**Date:** 2026-11-01  
**Scope:** Application Model / Debug Visualization / Local AABB / Line Mesh / Resource Reference Ownership / Transform Tree

### Decision

GLCEの現在のModel Domainでは、**Untextured MeshのDebug AABBを`model_resource_map_create()`で自動生成し、`model_resource_map_t`が対応するLine MeshのResource Reference RightとCoordinate Bindingを所有する**。

Debug AABBは、`model_assembly_config_t`が定義する通常の部品や組立構成ではなく、完成したUntextured Geometryから派生するApplication側の診断用Resourceとして扱う。そのため、Debug AABB用のLine Mesh ConfigやCoordinate BindingをAssembly Configへ要求しない。

現在の具体的な構成は以下とする。

1. `model_resource_map_create()`で各Untextured MeshをImportした後、対応するUntextured Geometryの**Local AABB**をRenderer Frontend経由で取得する。
2. Local AABBを`renderer_frontend_line_mesh_import_from_aabb()`へ渡し、通常のLine Mesh GeometryとしてImportする。AABB専用のRenderer Object、AABB専用Shader、AABB固有のDraw APIは設けない。
3. **Untextured Mesh 1件につきDebug Line Mesh 1件**を対応させる。現在のResource Mapでは`debug_line_mesh_count == untextured_mesh_count`とし、同じIndexで両者を対応付ける。
4. Debug Line MeshのCoordinate IDは元のUntextured Meshと同じ値を使用する。`model_resource_map_t`は、通常のMesh Collectionとは別に`debug_line_meshes`と`debug_line_mesh_coordinate_ids`を保持する。
5. Debug Line MeshのResource Nameは、元のUntextured Geometry Resource Nameへ`_debug_aabb`を付加して生成する。命名処理はModel Resource Map内部のPrivate Helperへ閉じる。現行の単一Resource Name方式に基づく命名であり、将来のComposite Registry Key導入時にはそのIdentity表現に合わせて見直す。
6. ImporterがRegistry上の既存ResourceをAcquireできる場合には、それを利用する。Resource MapがImport / Acquireによって得た**各Reference Right**を所有し、`model_resource_map_destroy()`で対応する回数だけReleaseする。RegistryがGeometry実体を所有する構造は変更しない。
7. Resource Map生成途中のRecoverable Failureでは、Import成功済みのDebug Line Meshの件数に基づいてReleaseし、確保したTemporary StorageをRollbackする。`DATA_CORRUPTED`後の扱いは既存Validation Policyに従う。
8. 描画時は、Resource MapからDebug Line MeshとCoordinate IDを取得し、対象Robotが所有する**個体固有Transform Tree**からWorld Matrixを取得して、Renderer Frontendの通常のLine Mesh Draw APIへ渡す。Robot個体自身はDebug GeometryをImport / Acquireしない。
9. 表示するBoxは**Local AABBをWorld Matrixで変換したもの**であり、回転後にWorld座標軸と平行なBounding Boxであることは保証しない。World AABBの再計算やCollision / Physics向けの境界Volumeは、このDebug Visualizationの責務に含めない。

現在のDebug AABB表示色は赤で統一する。これはSample Robotの診断表示における当面のApplication Policyであり、すべてのLine Meshや将来のDebug Visualizationへ同じ色を要求するものではない。

### Context

Model Domainでは、`model_assembly_config_t`を組立図、`model_resource_map_t`を製造準備済みの共有Runtime定義、`sample_robot_t`を個別の実機として分離している。Resource MapはMesh ResourceのReference RightとMesh–Coordinate Bindingを所有し、Robot個体は独立したTransform TreeとPostureを所有する。

Robotの関節に追従するAABBを表示するには、各部品のLocal AABBをLine Meshとして用意し、部品に対応するCoordinateのWorld Matrixで描画すればよい。

ここでDebug AABBをAssembly Configに記述させると、**元のGeometryから一意に導出できる診断用Resourceを、通常の組立図に重複して記述する**ことになる。反対に、各Robot個体の生成時や各Frameの描画時にAABBを生成すると、同じModel定義に対してResource ImportとReference Right管理を繰り返すことになる。

また、Untextured MeshとLine Meshは独立したRenderer Vertical Sliceである。Untextured側のRender ResourceがLine Geometryを直接所有・生成する構造にすると、Sibling Slice間に診断表示のためのDependencyが生まれる。

そこで、両Sliceを利用でき、かつ同じModel定義を複数Robotで共有するLifetimeを持つ`model_resource_map_create()`を、このDebug Resourceの生成・Ownership Boundaryとした。

### Rationale

- **組立図を診断用途から独立させられる。** Debug AABBの定義をConfigへ複製せず、Runtimeで取得したGeometryから導出できる。
- **既存のResource / Renderer機構を再利用できる。** Local AABB取得とLine Mesh Import / Drawを組み合わせるだけで、AABB専用のRenderer ResourceやShaderを必要としない。
- **Sibling Vertical Slice間の依存を作らずに済む。** Untextured GeometryとLine Geometryの組合せをApplication側Model Resource Mapで調整できる。
- **同一Modelの複数個体でResourceを共有できる。** Geometry Reference Rightは共有Mapが保持し、Robotごとに異なるWorld Matrixだけを適用する。
- **Meshと空間配置の責務分離を維持できる。** Debug Line MeshはCoordinate IDを持たず、Model Resource MapのBindingから描画位置を決定できる。
- **LifetimeとRollbackを同じOwnerに閉じられる。** Map Createが取得したReference RightをMap Destroyで返却し、途中失敗も成功件数に基づいて処理できる。
- **関節追従の診断に適した表現となる。** Local AABBを部品のWorld Matrixで変換することで、部品の位置・姿勢と同じTransform経路を検査できる。

### Rejected / Deferred Alternatives

- **Debug AABB用のMesh ConfigをAssembly Configへ追加する。** 元Geometryから導出可能な診断用Resourceを組立図に重複保持し、Configと診断実装を結合させるため採用しない。
- **Robot個体ごとにDebug GeometryをImport / Acquireする。** 同じ共有Model定義に対するResource RightとImport処理を個体数だけ増やす必要がない。
- **Frameごと、または表示切替のたびにAABBを生成する。** StaticなLocal AABBに対して不必要なResource生成 / 破棄を生むため採用しない。
- **Untextured Mesh RendererからLine Mesh Rendererを直接操作する。** Renderer Vertical Slice間のDependencyが発生するため採用しない。
- **AABB専用のRenderer Object / Shader / Draw APIを設ける。** 通常のLine Meshによる描画で成立するため導入しない。
- **World AABBを毎Frame再計算する。** 現在の目的は部品とTransform Treeの可視化であり、World軸に平行な境界BoxやCollision用Volumeを求めるものではない。
- **Debug Line Meshを通常のLine Mesh Collectionに混在させる。** 現行Resource MapではAssembly Config由来のLine Meshと、自動生成する診断用Line Meshの由来・件数・Bindingを区別する方が明確である。

### Consequences / Implementation Status

- `model_resource_map_t`に`debug_line_mesh_count`、`debug_line_meshes`、`debug_line_mesh_coordinate_ids`を設け、Untextured MeshとIndexで対応させる。
- `model_resource_map_create()`がLocal AABBの取得、名前生成、Line Mesh Import、Coordinate IDのCopyを行い、`destroy()`がResource RightのReleaseとOwned Arrayの解放を行う。
- Resource MapはDebug Line MeshのCount / Mesh / Coordinate IDをGetterとして公開し、ApplicationがRobotごとのWorld Matrixと組み合わせて描画する。
- Line Meshの描画は`GL_LINES`を用い、Line ShaderへView / Projection Matrixを更新する。これは既存のLine描画経路を正しく利用するための実装整備であり、新しいAABB専用APIではない。
- 2026-11-01時点で、Sample Robot 2個体の描画経路にDebug AABBを組み込み、ビルドと実行時表示を確認した。一方、正式な自動テスト・Failure Injection・他Mesh種別へのDebug Visualizationの横展開が完了したとは扱わない。
- `model_resource_map_create()`のMesh種別ごとのPrivate Helperへの分割や、他のRenderer Sliceへの実装横展開は別の作業として扱う。

### Related Decisions

- **2026-10-17「Application固有Modelが姿勢と診断描画の意味を管理し、Render Modelを汎用描画構成に限定する」:** AABBをApplication側の診断Semanticとし、Local AABBをTransformする判断を維持する。具体的な生成・Ownership Boundaryを本Decisionで確定する。
- **2026-10-30「Model Assembly Configを『組立図』、Resource Mapを『製造準備済みの共有定義』、Robotを『個別の実機』とする」:** Config / Map / Robotの責務とLifetimeを維持し、MapにDebug AABB由来のLine Mesh Reference Rightを追加する。
- **2026-10-31「Line MeshのColorをMesh単位からVertex単位へ移動し、大規模Voxel Grid描画に対応する」:** Debug AABBの赤色はLine GeometryのVertex Colorとして扱い、Mesh単位Color Uniformを復活させない。

### Revisit Conditions

- Debug Visualizationの種類が増え、Resource Mapでの派生Resourceの生成・Lifetime管理が肥大化した場合。
- Debug AABBをRuntimeで有効化 / 無効化する際、Resourceの遅延生成・解放やGeometry更新が必要になった場合。
- Animation / Deformation等により、GeometryのLocal AABB自体がRuntimeで変化する場合。
- World Axis-Aligned Bounding Box、Collision Bounding Volume等、現在のLocal AABB可視化とは異なるSemanticが必要になった場合。
- Composite Registry Key、Resource Hot Reload、Resource Identity変更等により、派生Debug Resourceの命名・共有契約を再検討する必要が生じた場合。

### Related Documents

- `design_notes.md`
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`
- `application/model/model_resource_map.c`
- `application/application.c`

---

## Decision: Model Frameworkを製造業のAssembly概念を主軸に構成し、Scene固有の表示責務から分離する

**Status:** Accepted / Target Architecture（責務・配置方針の確定。Source移動および将来Moduleの実装完了を意味しない）  
**Date:** 2026-11-02  
**Scope:** Application Model Domain / Manufacturing Semantics / Assembly / Scene Boundary / Resource Ownership / Directory Structure

### Decision

GLCEのModel Frameworkは、**製造業における部品・組立・製品構成の考え方を主軸**として構築する。ただし、CAD / PLM / 製造管理Systemそのものを実装することは目的とせず、現時点で描画と組立状態の表現に必要なConceptだけを採用する。

1. Application内のModel共通機構には`model_framework`という名称を維持し、その中心的な構成責務を`assembly/`へ置く。`model_framework`を一律に`model`または`assembly`へ改名しない。
2. **独立した`part/`または`part_definition/` Moduleは設けない。** 部品形状の描画Resourceは、対応するMesh Import PipelineからGeometry Registryへ登録する。Geometry Registryは描画用GeometryとそのRuntime Identity / Ownershipを管理するのであって、部品の材質規格・加工指示・公差等を網羅する製造業のPart管理台帳ではない。
3. Model Assemblyでは、組立図に相当する`model_assembly_config`、解決済みResource Reference RightとRuntime Bindingを保持する`model_resource_map`、Coordinate Hierarchyと姿勢計算を担う`model_transform_tree`を、既存の責務分離として維持する。これらの型・Lifetimeの詳細は2026-10-30のDecisionを基礎とし、本日決めたModel種別ごとの分離は後続Decisionで定義する。
4. `sample_robot`のような**機種固有の個体表現**はModel Framework自身の責務ではなく、そのModelを利用するScene側の責務とする。LiDAR計測点群、床Grid、監視UI、Scene固有のLine / Point等の**Visualization**も、原則としてModel Frameworkの外に置く。
5. Modelに所属するか否かは、描画Topologyや静的・動的という単純な属性だけでは判断しない。部品Geometryとそこから導出されたDebug AABBなど、設計対象に由来する表示はModel側の責務となり得る。一方、LiDAR本体の筐体はModelであっても、計測点群はSceneのVisualizationとなる。
6. Renderer / EngineはPart、Assembly、Robot、顧客仕様、Scene等のDomain Meaningを解釈しない。Application側がそれらを解釈してRenderer FrontendへMeshと描画Matrixを渡す既存Boundaryを維持する。
7. Product ConfigurationやAppearanceは製造業的な意味を持つが、塗装・Texture・UV・Material Assignment等を記述・生成する段階ではGraphics Domainの仕組みを利用する。**その境界を越えた外観情報の表現を、製造業のデータ構造へ無理に押し込まない。** 独立した`product_configuration/`や`appearance/`のRuntime合成Moduleを現時点では設けない。
8. Sponza等の一般的なGraphics Assetへの対応は追加用途とする。対応のために製造業を主軸としたModel Domainを汎用Scene Graphへ置き換えたり、全Scene DataをModelへ所属させたりしない。

上記はModel DomainとScene Domainの**責務上の境界**を定めるものであり、汎用Scene Graph、Scene Registry、Scene Owner Object等の新設を要求しない。具体的なScene Moduleの細分化は実際の用途に従う。

### Context / Discovery Process

#### 1. Resource Mapの肥大化という違和感から始まった

当初は、Modelを汎用的な描画構成として捉え、Untextured / Line / Point / UI等のMesh種別を一つのModel Assembly ConfigおよびResource Mapで扱う方向を検討していた。

Graphics Engineから見ると、この分類は自然である。RendererはMesh Type、Shader、Geometry Registry、Material等の描画方式に従ってResourceを分離しており、複数のMeshを組み合わせるScene / Modelも考えられるためである。

しかしGLCEのModel利用対象を、Robot、産業機械、設備等の製品・装置と考えると、同じMesh Typeであっても一つの組立図へ含めることが不自然なDataが存在した。単にResource MapのCollectionが増えていたこと以上に、**Resourceの種類とDataが成立する責務を同じ分類軸で扱っていた**ことが問題だった。

#### 2. 設計対象とScene表示の所属を具体例で検討した

次の例を通して、描画形式だけではModelへの所属が決まらないことを確認した。

| 対象 | 判断の根拠 | 基本的な所属 |
|---|---|---|
| RobotのLink / Housing | 部品・組立構成として設計される | Model |
| Robot部品から算出したDebug AABB | そのGeometryに従属する診断用派生Data | Model由来のDebug Resource |
| LiDARの筐体 | 製品・組立の設計対象 | Model |
| LiDARが実際に計測したPoint Cloud | 運用時の計測結果であり、製品の組立図ではない | Scene / Visualization |
| 操作Panelの筐体・固定表示面 | 製品設計で決定される部品・構成 | Model |
| Panel画面に表示する動的Content | 装置の組立定義とは独立して変化する表示 | Scene / Visualization |
| 床Grid・独立したGuide Line | Sceneの表示・補助情報 | Scene / Visualization |

特にDebug AABBはLine Meshで描画されるが、ModelのUntextured Geometryから生成され、部品のCoordinateに追従する。よって「Line MeshであるからModel外」と機械的に分類しない。

この区別は、2026-11-01「Debug AABBをModel Resource Mapで自動生成・所有し、Robot個体間で共有する」のOwnership Decisionと両立する。

#### 3. 製造工程の異なる責務を整理した

製造業では、Dataが必要になる理由と確定・変更される段階が異なる。

```text
Part / 部品設計
    Geometry、物理的材質、必要に応じた表面処理等

Assembly / 組立設計
    部品の構成、Coordinate、親子関係、組付け

Product Configuration / 顧客向け仕様
    塗装、色、Logo、仕様差等

As-maintained / 納品後の個体構成
    実際の改造・再塗装・交換等

Runtime State
    関節姿勢、Sensor計測値、操作画面の内容等
```

この分類は製品の成り立ちを説明する上で有効だが、上記の各段階へ必ず一つずつGLCE ModuleやRuntime Objectを設けるという意味ではない。

実際、現在のGLCEではPartの加工情報・公差管理・部品Revision追跡を必要としていない。描画用Geometryは既存のGeometry Pipeline / Registryで成立しており、Part Definitionを追加すると、必要性のない管理Objectが増える。

同様に、顧客向け塗装の指定が存在することは、GLCEがRuntimeでその塗装を生成・合成するべきことを意味しない。

#### 4. Manufacturing MaterialとRendering Materialは別の意味を持つ

製造業における材質指定（鋼材、アルミニウム等）、表面処理・塗装指示、およびRendererが必要とするPhong反射値・Texture等は、それぞれ異なる情報である。

Untextured Materialの色・反射値を、部品の基本的な見た目の近似として使うことはできる。しかしRendering Materialをそのまま物理的材質の完全な記録とは見なさない。

さらに、塗装やLogoのような顧客向けAppearanceを実際に表現する際は、Graphics Toolが生成するUV、Texture、Material Assignment等の構造が自然に現れる。**設計対象の意味を定義するManufacturing Domainと、その外観を表示するGraphics Domainの情報構造を同一視しない**こととした。

#### 5. 製造業の主軸を維持しつつ、一般Graphics Assetは追加経路とする

OBJ / MTLによるSponza等の描画を検討する過程で、すべてのAssetをPart DefinitionやProduct Configurationへ正規化する汎用Model Frameworkを構想することもできた。

しかし、そのためにManufacturing Domainの意味を曖昧にしたり、OBJを製造用部品図面として扱う必要はない。

GLCEでは製造業の組立・製品データを中心的な利用対象とし、一般Graphics Assetはその描画能力を利用する追加経路として扱う。Importの具体的な分類とMixed Modelの制約は次のDecisionで定義する。

#### 6. Frameworkと具体的なSceneを切り離した

`sample_robot`はModel Frameworkの利用例であり、Robot固有Postureや現在の個体状態を扱う。そのModelをSceneのどこに表示し、Point Cloud、Grid、UI等をどう組み合わせるかもScene側の関心である。

そのため、Model Frameworkを特定Robotや特定SceneのためのContainerにせず、必要なModel Assembly機構を提供する側へ限定することにした。

### Rationale

- 製造業の設計対象に対応した自然な概念境界を、GLCEの主要用途へ反映できる。
- ModelをMesh Typeの単純な総集合とせず、製品・装置の組立という意味に集中させられる。
- Part / Product Configuration等の概念を理解しながら、現時点で存在しないRequirementのためのFramework実装を避けられる。
- Scene固有のVisualizationや機種固有PostureをModel Frameworkから分離できる。
- Resource RegistryのOwnership / Identityと、部品・組立というDomain Meaningを混同せずに済む。
- Renderer FrontendのMesh + Matrix Boundaryと、Mesh Typeごとの独立Vertical Sliceを維持できる。
- 外観生成をGraphics Toolに任せる場合も、Manufacturing Domainの設計情報を無理にShader固有Dataへ置き換えずに済む。

### Rejected / Deferred Alternatives

- **すべてのMeshをModel Resource Mapへ集約する。** Scene由来Point / Line / UIと、組立対象Meshの成立理由やLifetimeが異なるため、Modelの責務が肥大化する。
- **製造業の全段階を`part/`、`assembly/`、`product_configuration/`、`as_maintained/`等の必須Moduleへ一対一対応させる。** Domain上の分類は有効でも、現時点のGLCEに同数のRuntime Objectは必要ない。
- **`part_definition`を描画用Geometry Registryの上位に設ける。** 加工・公差・Part Revision等を扱わない現状では、中間Objectだけが増える。
- **`sample_robot`やScene固有VisualizationをModel Frameworkへ包含する。** Frameworkが具体的Scene・機種固有Semanticへ依存する。
- **Sponzaを主たる設計対象として一般Scene GraphへModel Frameworkを作り替える。** 製造業由来のGLCE固有Domainを、一般Graphics Assetの都合に合わせて歪める。
- **製造業のMaterialやProduct Configurationを、Renderer Material / TextureのData Modelと常に一対一に対応させる。** 材質指定、塗装仕様、描画上の表現には異なるMeaningとAuthorityがある。

### Consequences / Target Boundary

```text
Application
├── model_framework/
│   └── assembly/              // 共通の組立機構とModel種別ごとの構成
│
└── scene/                     // 具体的なSceneの構成・使用例
    ├── sample_robot/          // Model Frameworkを利用する機種固有Module
    └── visualization/         // Model外のPoint / Line / UI等（必要時）

Engine / Renderer
└── Mesh / Geometry / Material / Texture Resource
    // Model、Robot、SceneのDomain Meaningを持たない
```

このDirectoryは**Target Architectureの説明**であり、`scene/`の汎用実装や全Directoryの作成を直ちに要求しない。

- `model_assembly_config_t`を組立図、`model_resource_map_t`をResource参照の共有Runtime定義、機種固有Instanceを個体状態とする三者分離は維持する。
- Resource MapはRegistryのResource実体を所有せず、Import / AcquireしたReference Rightを所有する。Configから必要なBindingと初期Tree Templateを構築し、Configの早期破棄を可能にする現行Lifecycleは維持する。
- Modelに所属しないStandalone Line / Point / UI等のReference Rightは、Renderer Frontendを通じてImport / AcquireしたApplication / Scene側の利用Moduleが所有する。正常な利用終了時のReleaseと、部分失敗時のRollbackも当該Ownerが担当し、Model Resource MapへこれらのRightを移さない。
- Standalone利用でもResource実体・Identity・Reference CountのAuthorityはRenderer内部のRegistryに残る。Standalone Meshを利用するためにModel Assembly Config、Model Resource Map、Model Transform Treeを生成する必要はない。
- Model Resource Mapが所有するRightとApplication / Sceneが所有するStandalone Rightは、いずれもRenderer Frontendの終了前に返却する。Model由来のDebug AABBは従来どおりResource MapがReference Rightを所有し、通常のStandalone Visualizationとは区別する。
- Debug AABBは例外的なModel構成Partではなく、Model Geometryから派生するDiagnostic ResourceとしてMapが管理できる。
- RendererにManufacturing / Scene固有Conceptを追加しない。
- Source移動後のInclude Path、C Symbol名、共通Error Type等の物理的整理は、実装・Review時に確定する。

### Revisit Conditions

- 実際に公差、Part Revision、部品交換、設計BOM等のPart固有の永続Dataを管理するRequirementが生じた場合。
- GLCE内部で顧客仕様の変更や塗装の動的合成を管理するRequirementが生じた場合。
- Scene固有Moduleから共通Scene機構を抽出すべき具体的な重複・Ownership要求が確認された場合。
- ModelとVisualizationの境界が、実際の産業用途に対して継続的な不自然さを生む場合。
- 製造業以外のPrimary Use CaseへGLCEの目的そのものが変更された場合。

### Related Decisions / Documents

- 2026-10-27「Application–Engine間の描画InterfaceをMesh単位とし、Model概念をEngine全体から分離する」
- 2026-10-28「Modelの組立図・Resource参照Map・個体状態を概念分離し、型名とApplication内の命名を再編する」
- 2026-10-30「Model Assembly Configを『組立図』、Resource Mapを『製造準備済みの共有定義』、Robotを『個別の実機』とする」
- 2026-11-01「Debug AABBをModel Resource Mapで自動生成・所有し、Robot個体間で共有する」
- 本日付「AssemblyをUntextured / Textured Modelの独立Sliceに分離し、同一Model内の混在を禁止する」
- `design_notes.md`
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`

---

## Decision: AssemblyをUntextured / Textured Modelの独立Sliceに分離し、同一Model内の混在を禁止する

**Status:** Accepted / Target Architecture（Untextured Modelの既存実装を基礎とする。Textured ModelおよびDirectory再編は未実装）  
**Date:** 2026-11-02  
**Scope:** Application Model Framework / Assembly / Untextured Model / Textured Model / STL / OBJ / Resource Map / Mesh Pipeline / Import Policy

### Decision

1. Model FrameworkのAssemblyを、`untextured_model/`と`textured_model/`の**独立したModel Slice**へ分離する。名称は対応するShader、Mesh、Geometry Registry、Import Pipelineの`untextured` / `textured`と揃える。
2. **一つのModel Assemblyを構成する通常のMesh Geometryは、UntexturedまたはTexturedのどちらか一方に限定する。** 同一Model内でSTL由来のUntextured MeshとOBJ由来のTextured Meshを混在させない。これはGLCEのModel Composition Policyであり、ファイル形式一般の制約ではない。
3. Untextured Modelは、STLを基本的なGeometry Import経路として、Untextured Mesh / Geometry Registry / Materialを利用する。Textured Modelは、OBJ / MTL等を外観付きAssetの基本的なImport経路として、Textured Mesh / Geometry Registry / Material / Textureを利用する。
4. 両Modelは**独立した完成済みModel**であり、Textured Modelの生成にUntextured Modelの構築・参照・変換を必須としない。同一の製品に由来していても、Base Geometryの共通Runtime Objectや、両Model間で共有するGeometry ID / VBOを要求しない。
5. AssemblyのCoordinate Hierarchy、Transform Tree等、実際に共通するInfrastructureは共有してよい。ただし共有という理由でUntextured / TexturedのMesh Resource Registry、Material Registry、Importer、Resource Right Ownershipを統合しない。
6. **混在禁止はModel Assemblyの境界に限る。** SceneではUntextured Model、Textured Model、Standalone Line / Point / UI等を並置できる。別Model間でCoordinateや関節姿勢を共有するためのCross-model Transform Bindingは現時点では導入しない。
7. Model由来のDebug AABBをLine Meshで生成してResource Mapが所有することは、上記の混在禁止に抵触しない。Debug AABBは通常のAssembly構成Geometryではなく、Untextured Geometryから派生する診断用表示Resourceだからである。通常のPoint / Line / UI AssetをModel Assemblyへ一律に所属させる方針は撤回する。
8. OBJ / MTLを「Product Configuration適用済み」、STLを「未適用」と捉えるのは**GLCEの利用・Import Policy上の解釈**であり、外部File Formatの定義ではない。OBJにはUVやMaterial指定がない場合もあり、STL自体は物理的材質情報を完全に表現しない。各Loaderが受け付ける必須属性・不完全なOBJの扱い等は、具体的なTextured Model実装時に定める。
9. 今回、`base_model + appearance = configured_model`のRuntime合成、共通中間Model Object、汎用Geometry Source、Shader間のGeometry共有Frameworkは導入しない。Product Configurationが適用された外観Dataは、GLCE外部のCAD / Graphics Toolで生成された完成済みAssetとしてImportできる。

### Target Directory Structure

```text
application/
├── model_framework/
│   └── assembly/
│       ├── core/
│       │   ├── model_types.h
│       │   └── model_err_utils.h/.c
│       │
│       ├── model_transform_tree.h/.c
│       │
│       ├── untextured_model/
│       │   ├── model_assembly_config.h/.c
│       │   └── model_resource_map.h/.c
│       │
│       └── textured_model/                 [Future]
│           ├── (Textured固有Assembly Config)
│           └── (Textured固有Resource Map)
│
└── scene/
    ├── sample_robot/
    │   └── sample_robot.h/.c
    └── visualization/                 [Future / Scene-specific]
```

- `model_framework`を親Directoryとし、`model_framework/assembly/`へ共通機構を配置する。
- `untextured_model/`は既存の`model_assembly_config`および`model_resource_map`を整理する移行先である。
- `textured_model/`は将来導入する。**Cのglobal Type / Function Symbolが既存Untextured側と衝突しない命名**を必要とするため、具体的なFile / API / Type名はTextured Model実装時に確定する。既存名称の一律改名は本Decisionの必須条件にしない。
- 共通Transform Treeや共通Error Utility等は、両Sliceの需要が実在する限り共通Areaに残す。架空の将来用途だけを根拠に共通Moduleを増やさない。
- `scene/`は具体的な利用側の所属先を示す。新たなGeneric Scene Frameworkの実装を意味しない。

### Context / Design Evolution

#### 1. 製品構成と描画Representationを一つのModel Objectへ押し込まない

製造業のModelは、部品形状・組立構成と、顧客向けの塗装・仕上げ等を分けて理解できる。

```text
Base Definition + Appearance Specification = Configured Result
```

という関係は概念として自然であり、標準設計Dataと顧客向けDataの双方が存在することも不自然ではない。

しかしこの関係をGLCEのRuntime Objectとして直接表現しようとすると、Base Modelの生成・所有、Appearanceとの対応付け、UV / Material Binding、Configured Modelへの変換、結果のReference RightとLifetimeなどを定義する必要がある。

特に現在のModel Importで重要なのは、各Import経路がすでに固有の描画Representationへ向かうことである。**Textured ModelはPipelineの早期段階でTextured Geometryとして構築され、Untextured Modelを共有入力として利用しない。** この事実を無視して概念的な合成式をRuntime Architectureへ強制しない。

#### 2. Vertex LayoutとOBJのIndex構造が異なる

Untextured GeometryではPosition / Normal等を持つVertexを扱い、Textured GeometryではさらにUV等のAttributeが必要になる。

OBJではPosition、Texture Coordinate、Normalが独立したIndexで参照され得る。同じPositionを複数のUVで使用するUV Seam等があるため、Textured Vertexへ展開するとUntextured VertexとElement数やIndex構造が一致するとは限らない。

同じ製品に由来するGeometryだからという理由だけで、共通Vertex Array、同一Geometry ID、同一GPU VBOを要求すると、異なるRenderer SliceのRepresentationを調整するための新たな中間層や特別処理が必要になる。

現在のGLCEでは、**論理的な製品形状の同一性と、描画用GPU Resourceの物理的共有を別問題として扱う**。UntexturedとTexturedは各々のImport Pipelineから必要なResourceを構築する。

#### 3. Modelの分類名称を検討した

一時は、Product Configurationの適用前後を表す`base_model` / `configured_model`、`unconfigured_model` / `configured_model`という名称を検討した。

しかし`base_model`はTextured Modelにとって必須の入力であるという誤解を生みやすい。また、`configured`というDomain NamingとUntextured / Texturedという描画方式は完全には一致しない。例えば単色塗装はUntextured Shaderで描画でき、Textureを使う未塗装表面も存在し得る。

GLCEの今回のDirectoryは、製品の工程段階そのものではなく、**完成済みModelを扱う描画Pipelineの違い**を示すことにした。これにより既存のShader、Mesh、Geometry Registryの命名と揃い、実際のOwnership / Import経路を読み取りやすくなる。

#### 4. 同じAssembly内での混在を禁止する理由

一つのAssemblyにUntextured / Textured Geometryを混在させると、Assembly Config、Resource Map、Import / Release、Validation、Resource Reference Right、Rollback等の組合せ管理が増える。

また、製造業の標準設計成果物と顧客向けのGraphics Assetは、別々の成果物として取り扱うことができる。両者を一つの組立図へ同時に混在させることは、現在のGLCEで必要な操作ではない。

そのため、**一つのModelは一つの主たるMesh Pipelineに属する**という制約を採用し、各Sliceの独立性・Lifecycleの局所性を優先する。

なお、Mixed Modelの制約はScene全体へ適用しない。Sceneでは両Modelを組み合わせられる。ただし、その組合せによる共有関節・共通Coordinateの同期は未解決の将来課題であり、混在禁止のCostとして明示的に認識する。

#### 5. Debug AABBは独立Pipeline利用の例外ではない

Untextured ModelのDebug AABBはLine Meshであるが、Model内の別種の通常構成MeshとしてImportするのではなく、Untextured GeometryのLocal AABBから派生し、同じCoordinate Bindingを使用する診断用Resourceである。

そのため、2026-11-01のDecisionで定めたResource Mapによる生成、Reference Right管理、個体間共有、Transform適用を維持する。Line / Point / UI等の一般Dataを一つのModelへ集約することとは区別する。

### Accepted Import / Ownership Model

```text
製造業の設計Data
    │
    ├── STL等（基本形状のImport経路）
    │       ↓
    │   Untextured Model Assembly
    │       ↓
    │   Untextured Mesh Import / Geometry Registry
    │       ↓
    │   Untextured Model Resource Map
    │
    └── OBJ / MTL等（外観付きAssetのImport経路）
            ↓
        Textured Model Assembly       [Future]
            ↓
        Textured Mesh Import / Geometry Registry
            ↓
        Textured Model Resource Map   [Future]

Scene
    ├── Untextured Model Instance
    ├── Textured Model Instance
    └── Standalone Visualization (Point / Line / UI)

Renderer Frontend
    ← Mesh + World Matrix
```

上図はConceptとResource Operationの方向を表すものであり、`Resource Map`がGeometry Registryの実体をOwnするという意味ではない。**RegistryがResource実体を所有し、各Model Resource Mapは取得したReference RightをOwnする**。同型個体が同じModel Resource Mapを共有し、各々のTransform TreeとPostureを持つ従来の構造を維持する。

### Rationale

- Model内のResource Collectionを一つの主たるMesh Typeへ限定し、`model_resource_map`の責務・Validation・Release Pathを局所化できる。
- Meshごとの独立Vertical SliceをApplication Model Frameworkまで維持できる。
- Untextured / Texturedで異なるVertex LayoutやIndex展開を、共通Geometry Representationへ無理に押し込まない。
- `base_model`という必須中間Objectを経由せず、それぞれのImport経路だけでModelを成立させられる。
- 同じ製品に由来する標準設計Dataと外観付きDataを、異なる成果物として独立に保持できる。
- Modelを組み合わせる自由度をScene側へ残し、RendererはMesh + Matrix Boundaryを維持できる。
- Debug AABB等、Modelに由来する診断ResourceのOwnershipを保ちながら、Scene由来の通常Line / Pointを排除できる。

### Rejected Alternatives

- **Untextured / Textured / Point / Line / UIのすべてを単一Assembly Config / Resource Mapへ格納する。** 由来・描画経路・Lifetimeが異なるResource Collectionを同じModelへ集約することになる。
- **Untextured Modelを必須のBase Objectとし、Appearanceを適用してTextured Modelを生成する。** 現行PipelineではTextured Geometryが最初から独立して構築されるため、実需要のない中間ObjectとConversion / Lifetime Contractを増やす。
- **両Modelで同一Geometry Registry / VBOを強制的に共有する。** Vertex LayoutとOBJの属性Index / UV Seamの差を吸収するため、現在のVertical Slice境界を複雑化する。
- **共通の汎用Geometry Source / Common Model Registry / Appearance Composition Frameworkを先行導入する。** 利用要求に先行して抽象化・中間Storage・責務・Validationを増やす。
- **`base_model` / `configured_model`等の工程段階をModel Directory Nameとする。** Runtime実装では両Modelは対等であり、Shader / Geometry / Pipeline名に沿う`untextured` / `textured`の方が直接的である。
- **一つのScene内でもUntextured / Texturedを混在禁止とする。** Scene固有の利用・Visualizationまで制約する必要はない。

### Deferred: Base Definition + Appearance = Configured Model

次のConceptは将来の有力な拡張候補として残すが、**本Decisionによって実装を約束しない**。

```text
製品の標準設計Data（Base Definition）
              +
顧客向け塗装・仕上げ・外観（Appearance）
              ↓
顧客向け完成外観（Configured Model）
```

この関係は製造業の製品構成を説明する上で自然であり、将来GLCEで同一製品の標準設計Dataと顧客向け外観Dataを関連付けることもできる。

例えば以下の用途が考えられる。

- **Base View:** 標準設計Dataを白色・単色等で表示し、形状・組立構造を確認する。
- **Configured View:** 顧客向けTexture・塗装・Logo等を反映した完成外観を表示する。
- 同じ製品に対応する2種類のModelを切り替える、またはGeometry差を比較する。

単に白色表示へ切り替えるだけならTextured Geometryに単色Shader / Materialを適用する方式もあり、必ずしもBase Geometryを別保有する必要はない。一方、**標準図面と顧客向け完成Dataを異なる正本・成果物として比較する**用途では、Untextured / Textured双方のGeometryを独立保持する合理性がある。

実現時には、設計Revision、Part / Coordinateの対応、Geometry差異、2種類のModelのIdentity、両ModelのLifecycle、Appearance適用方法、Sceneでの切替等を具体的に検討する。その要求が成立するまで、中間Model Objectや共通Geometry Sharingを先行導入しない。

### Consequences / Implementation Scope

- 現在の`model_framework`配下の既存Untextured Modelを、将来的に`assembly/untextured_model/`へ整理する。
- 共通のCoordinate Tree / Error Utility等を`assembly/`の共通Areaへ残せるが、Textured側が必要とする具体的APIは新Sliceの実装時に決定する。
- 通常のLine / Point / UIを`model_assembly_config_t`や`model_resource_map_t`へ横展開する方針を変更する。既存FieldやCodeの撤去は移行作業として別途実施し、現段階で削除完了とはしない。
- Untextured ModelのDebug AABB生成・Ownershipは継続する。これは通常のLine Modelを組立図へ追加することと同義ではない。
- Textured Modelは別途実装する。OBJ Loader、MTL / Textureの取り扱い、Geometry生成、Material / Reference Right / Rollback、Validation、Source Path等の具体仕様は、そのWorkで確定する。
- Model内Mixed Geometryを要求する利用例が発生した場合は、Scene側CompositionやCross-model Transformの方が適切かを先に検討する。
- 2026-10-30のConfig / Map / Instance三者分離、Config早期Destroy、MapのReference Right所有、Tree TemplateからのClone等の**成立済みLifecycle / Ownership契約は維持する**。
- 今回のDecisionはTarget DirectoryとImport Policyの採用であり、Untextured / Texturedの全実装と移行完了を意味しない。

### Revisit Conditions

- 1つの製品Assembly内でUntextured / Textured Geometryを統合した共通Coordinate Hierarchyが実際に必要となり、Scene側のCompositionでは適切に表現できない場合。
- Runtimeで顧客仕様を変更する、Appearanceを合成する、同一Geometryに異なるUV / Materialを適用する等の要件が明確になった場合。
- Untextured / Textured双方で同一GeometryのCPU / GPU Storage重複が実測上問題となり、共有表現の導入価値が明確になった場合。
- OBJ以外の3D Asset FormatやShader方式を導入し、Untextured / Texturedの2分類だけでは実際のModel Domainを表現できなくなった場合。
- 大規模Scene、Animation、Robotの複合構成などでCross-model Transform Bindingが必要となった場合。
- Debug / Derived Visualizationが増加し、現行Resource Map内での生成・Ownershipに独立した責務境界が必要となった場合。

### Related Decisions / Documents

- 本日付「Model Frameworkを製造業のAssembly概念を主軸に構成し、Scene固有の表示責務から分離する」
- 2026-10-09「Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する」
- 2026-10-27「Mesh ConfigのSemantic OwnerをMesh Moduleとし、Coordinate BindingをModel Configへ分離する」
- 2026-10-27「Application–Engine間の描画InterfaceをMesh単位とし、Model概念をEngine全体から分離する」
- 2026-10-30「Model Assembly Configを『組立図』、Resource Mapを『製造準備済みの共有定義』、Robotを『個別の実機』とする」
- 2026-11-01「Debug AABBをModel Resource Mapで自動生成・所有し、Robot個体間で共有する」
- `design_notes.md`
- `glce_renderer_resource_model_workplan.md`
- `glce_near_term_todo.md`

---

## Decision: ValidatorをObject単位に一本化し、ENABLE_VALID_DEEPで検証範囲を制御する

**Status:** Accepted  
**Date:** 2026-11-08  
**Scope:** Validation Architecture / Build Configuration / Performance / Diagnostics

### Decision

GLCEでは、同一Objectに対してValidation Depthの異なる複数のObject Validatorを設ける構造を廃止し、原則として`*_is_valid()`へ一本化する。

Validatorは対象型のCanonical Modelを検証対象とするが、実際に実行するValidationはCompile-time Configurationである`ENABLE_VALID_DEEP`によって制御する。

- `ENABLE_VALID_DEEP = 0`：O(1)のValidationのみ実行する。
- `ENABLE_VALID_DEEP = 1`：O(1)およびO(n)以上のValidationを実行する。

計算量は、Validator自身の処理だけでなく、呼び出すHelperやAPIの内部処理も含めて判断する。

Memory SafetyやBounded Executionを目的とするValidationについても、O(n)以上の場合は例外なく`ENABLE_VALID_DEEP`による制御対象とする。

一方、API本来のOperationやChecked Preconditionは、計算量だけを理由として無効化しない。

ValidatorのCallerはValidation Depthを選択しない。DEBUG_BUILD / TEST_BUILD等のBuild ModeとAPI固有Policyに基づいてValidatorを呼び出すかどうかを決定し、検証範囲の制御はValidator内部に閉じ込める。

Canonical ModelそのものはBuild Configurationによって変更しない。`ENABLE_VALID_DEEP = 0`では検証範囲が限定されるため、Validatorの成功はFull Validationの成功を意味しない。

### Context

従来のGLCEでは、Shallow ValidatorとCanonical Validatorを分離し、Public APIのOperation Semanticsや計算量に応じてCallerがどちらを使用するか決定していた。

この方式は、軽量なValidationと完全なOwnership Closure Validationを区別できる一方、同一Objectに複数のValidatorが存在する。

ObjectのInternal RepresentationやInvariantを変更する場合、それぞれのValidatorにどの条件を反映するか検討する必要があり、Validator間の責務分担や検証順序も変更対象となる。

また、Sponzaのような大規模Modelを扱う段階で、Validation Costがより重要な課題となった。

例えば、大量のNodeを持つTransform Treeに対して、個々のOperationのたびにTree全体のCanonical Validationを実行すると、Operation自体の計算量よりValidation Costが支配的になる可能性がある。

特に、TEST_BUILDで大規模Modelを描画・操作したい場合、DEBUG / TESTというBuild ModeだけでDeep Validationの実行を決定する構造では、通常の動作テストが現実的な時間で実行できなくなる可能性がある。

そこで、Build ModeとValidation Costを独立させることを検討した。

当初はCanonical Validatorを常にFull Validationとして維持し、Caller側でDeep Validationの実行を切り替える案も検討した。

しかし、この方式ではValidation Depthの制御が各Callerへ分散し、Shallow / Canonicalの使い分けに関する判断も残る。

最終的に、ObjectのInvariantを検証する入口を一本化し、その内部で検証コストを制御する方式を採用した。

### Rationale

- 一つのObjectについて、検証条件を原則一箇所から把握できる。
- ObjectのRepresentation変更時に、複数のValidator間で検証条件を同期させる必要がなくなる。
- CallerがValidation Depthを選択する責務を持たずに済む。
- Validator内部の変更がCallerの実装へ波及しにくくなる。
- DEBUG / TESTとValidation Depthを独立して設定できる。
- Sponza等の大規模ModelをTEST_BUILDで実行しやすくなる。
- Full Validationが必要な場合は、`ENABLE_VALID_DEEP = 1`によって診断能力を高められる。
- Memory Safetyを理由とした例外規則を設けず、計算量による分類を一貫して適用できる。

特に、Validation Architectureの単純化を重視する。

従来方式では、CallerがOperationごとにValidation Depthを判断していた。新方式では、CallerはValidatorを実行する必要性だけを判断する。

この責務分離によって、Validation Costの調整をObject Validator内部に局所化する。

### Rejected Alternatives

- **Shallow ValidatorとCanonical Validatorを併存させる。** 同じObjectのInvariantが複数のValidatorに分散し、変更時の整合性管理が必要になる。
- **Canonical Validatorを常にFull Validationとし、Callerが実行を切り替える。** Validation Depthの制御がCallerへ分散し、Object Validatorの一本化による効果が弱くなる。
- **TEST_BUILDでは必ずFull Validationを実行する。** 大規模Modelの通常動作テストに対する実行コストが大きくなる。
- **Memory Safetyに必要なO(n)以上のValidationだけは常時実行する。** 計算量による分類に例外が生まれ、検証範囲の判断が再び複雑になる。
- **Runtime ParameterでValidation Depthを選択する。** Validatorの動作をRuntimeで切り替える必要はなく、Compile-time Configurationで目的を達成できる。

### Consequences

- 既存のShallow ValidatorはCanonical Validatorへ順次統合する。
- O(n)以上の診断用Validationは、Validator内部で`ENABLE_VALID_DEEP`によって条件付きコンパイルする。
- Private Validation Helperへの分割は引き続き許容するが、Validation Depth別のObject Validatorは設けない。
- `ENABLE_VALID_DEEP = 0`では、破損したObjectに対するMemory SafetyやBounded Executionを完全には保証しない。
- Build Configurationに関係なく、正しく実装されたOperationがCanonical Modelを維持するという契約は変更しない。
- Validation Report等でValidator結果を提示する際は、Full Validationの実施有無を区別する必要がある。
- 既存Moduleを一括変更することは要求せず、変更対象Moduleから順次新方式へ移行する。

具体的なValidation Cost Classification、条件付きコンパイル、Automatic ValidationおよびFail-stopの規則は`validation_policy.md`を正本とする。

### Revisit Conditions

- 大規模Modelで`ENABLE_VALID_DEEP = 0`でもValidation Costが実測上問題となる場合。
- Deep Validationを無効化したことによるCorruption Detectionの遅延が、特定Moduleで許容できない問題となる場合。
- Build Configuration単位ではなく、対象ObjectやOperation単位でValidation Depthを制御する具体的な要件が発生した場合。

### Related Documents

- `validation_policy.md`
- `config/build_config.h`
- `glce_near_term_todo.md`

---

## Decision: Callerが保証する内部契約に基づくINVALID_ARGUMENTの再分類を許容する

**Status:** Accepted  
**Date:** 2026-11-08  
**Scope:** Validation / Result Classification / Internal Integrity / Fail-stop

**Updates:** 2026-10-03「caller-controlled input failureとestablished internal state corruptionを区別し、`DATA_CORRUPTED`をvalidator failureから機械的に導出しない」の内部Module間Result Propagationに関する判断を限定的に改訂する。

### Decision

Calleeは、自身が観測できるInput Contractに従ってError Classificationを行う。

Callerから渡されたInputがRequired Validityを満たさない場合、CalleeはそのInputの生成元やCallerの内部状態を推測せず、通常どおり`INVALID_ARGUMENT`等を返す。

一方、Callerは、自身が保証するEstablished Internal Stateまたは成立済みInternal Contractに照らして、下位APIから返された`INVALID_ARGUMENT`が通常のOperationでは成立し得ず、内部整合性の破綻を示すと判断できる場合、当該Call Siteで`DATA_CORRUPTED`へ再分類してよい。

この再分類はCall Siteごとの明確な根拠を必要とする。

汎用Result Converterによる一律変換は行わない。

### Context

従来のResult Classificationでは、CalleeがCallerのContextやValue Provenanceを推測して`INVALID_ARGUMENT`を`DATA_CORRUPTED`へ再分類しない方針を採用していた。

この考え方は、Module間の責務境界を明確にする上で有効である。

しかし、Model FrameworkのAssembly ConfigやTransform Treeの構築・複製を検討する中で、別の問題が明らかになった。

Calleeが受け取るInputについて、Caller側ではすでにValidであることが内部契約として保証されている場合がある。

このとき下位APIから`INVALID_ARGUMENT`が返されたなら、Caller側では成立済み内部契約が破綻した可能性を判断できる。

それにもかかわらず、単純に`INVALID_ARGUMENT`を伝播すると、CallerはRecoverable FailureとしてCleanupへ進む可能性がある。

しかし、内部状態の整合性を信頼できない場合、そのCleanup自体が二次破壊を引き起こす危険がある。

そこで、CalleeのInput Classificationを維持しながら、Caller自身が保証する契約に限ってResult Classificationを変更できる方式を採用した。

### Rationale

- CalleeはCallerの内部事情を知らず、自身のInput Contractだけを扱えばよい。
- Callerは自身が保証するEstablished Internal StateやInternal Contractを根拠として、Failureの意味をより正確に判断できる。
- Recoverable FailureとInternal Integrity Failureを区別できる。
- Internal Integrity Failureを検出した際にFail-stopへ移行し、危険なCleanupを回避できる。
- 汎用Result ConverterへContext依存の判定を持ち込まずに済む。
- 再分類の根拠を個々のCall Siteで確認できる。

### Rejected Alternatives

- **CalleeがCallerのContextを推測して再分類する。** Calleeの責務外にある情報を要求することになる。
- **すべての`INVALID_ARGUMENT`を`DATA_CORRUPTED`へ変換する。** 通常のInput FailureまでInternal Corruptionとして誤分類する。
- **汎用Result Converterへ再分類を追加する。** Call Site固有の契約を汎用変換処理では判断できない。
- **Callerでも常に`INVALID_ARGUMENT`をそのまま伝播する。** Caller自身が内部契約の破綻を判断できる場合にもRecoverable Cleanupへ進む可能性がある。

### Consequences

- Resultの再分類は個別のCall Siteで行う。
- `INVALID_ARGUMENT`が返されたという事実だけでは再分類しない。
- Temporary Valueの生成ミス等、Established Internal Stateの破損を示す根拠がないFailureは、機械的に`DATA_CORRUPTED`へ変換しない。
- `DATA_CORRUPTED`へ再分類した場合は、通常のFail-stop規則に従う。
- 既存のResult Propagationを一括変更せず、変更対象Moduleから順次適用する。

2026-10-03のDecisionで採用した、Caller-controlled InputとEstablished Internal Stateを区別する原則、およびCalleeがInput Provenanceを推測しない原則は維持する。

変更するのは、Caller自身が成立済み内部契約の違反を判断できる場合に、そのCall Siteでの限定的な再分類を許容する点である。

詳細なResult ClassificationとFail-stopの規則は`validation_policy.md`を正本とする。

### Revisit Conditions

- 同じ再分類処理が多数のCall Siteへ広がり、明確な共通Contractが抽出できる場合。
- Result Codeだけでは内部契約違反と通常のInput Failureを識別できず、追加のError Contextが必要となる場合。
- Process IsolationやIPC導入により、ResultとFailure Contextの伝播方式を再設計する必要が生じた場合。

### Related Documents

- `validation_policy.md`
- 2026-10-03「caller-controlled input failureとestablished internal state corruptionを区別し、`DATA_CORRUPTED`をvalidator failureから機械的に導出しない」
- `boundary_model.md`

---

## Decision: SceneをApplication固有Stateと描画処理のOwnerとし、Applicationを実行基盤のOrchestratorとする

**Status:** Accepted / Scene Context・共通vtableを導入（STL Viewer接続・描画確認済み、Sample Robotのvtable対応は未完了）  
**Update (2026-11-19):** 独立Engine Event Systemを撤去した。ApplicationはPlatform Systemから`platform_event_view_t`をBorrowしてSceneへ渡す。以下の「Event SystemをApplicationがOwnする」「Engine Event ViewをSceneへ渡す」とする構成は2026-11-18時点の履歴であり、現在のEvent Integrationは2026-11-19 Decisionに従う。  
**Date:** 2026-11-13  
**Update (2026-11-16):** STL Viewerも独立SceneとしてOrbit Camera、Light、Render Packet、STL / Debug Geometry Resourceおよび`create / destroy / update / draw`を実装し、描画・Camera初期配置の動作を確認した。2種類のConcrete Sceneで基本的なLifecycleとRenderer Frontend Borrowの構造が成立した。当時はScene共通Interface、Scene Manager、vtable等の抽出を未決定としていた。  
**Update (2026-11-18):** 2種類のConcreteが存在する状態でScene共通Lifecycleを検討した結果、`scene_context_t`と`scene_vtable_t`を導入した。Applicationが保持するSceneの所有先をScene Contextへ一本化し、STL Viewerは共通vtable経由で描画できることを確認した。Adapter / 動的Registry / 汎用Scene Graphは導入しない。Sample RobotのConcrete自体は存在するが、共通vtableへの接続は未完了である。  
**Scope:** Application / Scene / Scene Context / Lifecycle / Camera / Light / Render Packet / Renderer Frontend / Ownership / Result Domain / Abstraction Timing

### Decision

GLCEのApplication Layerでは、実行基盤を管理する`application.c`と、個別の表示・操作内容を管理するScene Moduleを明確に分離する。

1. **Applicationは実行基盤のOrchestratorとする。** ApplicationはPlatform System、Event System、Renderer Frontend、Application Frame State、Diagnostics、Asset Root等の共通基盤を管理し、frameごとのevent取得、diagnostics、Scene Update / Drawの呼び出し、framebuffer操作、buffer swap等を組み立てる。Applicationは特定SceneのRobot Posture、Camera操作、Light設定、Render Packetの構築内容を直接管理しない。現在Application側に残るOpenGL framebuffer操作のEngineへの移管は別Workとし、本Decisionでは変更しない。
2. **SceneはそのSceneの成立に必要なStateとResourceのOwnerとする。** Sceneは、自身で利用するModelの共有Resource Map、個体状態、Scene固有のLine / Point等の表示Resource、Camera、Light、Render Packet等の構築・利用・破棄を担う。これは、Scene固有の値をApplicationへ集約しないというOwnershipの判断であって、全Sceneに同一のResource構成を強制するものではない。
3. **SceneのLifecycleを`create / destroy / update / draw`の4操作を基本として整理する。** `create`はScene Resourceと初期Stateを成立させ、`destroy`は所有ResourceのLifetimeを終了する。`update`はEngine Event Viewや経過時間等をもとに、Robot Posture、Camera入力・視錐台等のScene Stateを更新する。`draw`はSceneの現在状態から必要な描画情報を組み立て、Renderer Frontendへ描画Stateを設定してDrawを実行する。描画前にModel Matrix等を求める処理も、その用途に従ってScene内部で構成する。
4. **CameraとLightのScene固有PolicyをSceneへ置く。** Sample Robotでは`flight_camera_t`、Camera Key Binding / Speed、Window Resize時の視錐台更新、View / Projection Matrix取得、`directional_light_t`および`ambient_light_t`の初期化・利用をSceneで管理する。View / Projection Matrixの現在の保持・キャッシュ方法はSceneの実装詳細であり、全Sceneに同じField構成を要求しない。Engine側のCamera Primitive、Light ValueおよびそれぞれのSemanticsは変更しない。
5. **SceneはRender Packetの生成・利用を担当し、Renderer FrontendはModelやScene固有Semanticsを解釈しない。** 現行Sample RobotはScene-ownedなRender Packetを`draw`で構築し、Untextured / Line Meshに必要なView・Projection・Light StateをRenderer Frontendへ設定してから`renderer_frontend_draw_packet()`を実行する。Draw RequestはEngine側から見たMeshとMatrix等の描画情報とし、Robot関節・Model Assembly・Scene Identity等をRendererへ持ち込まない。Packet内の個別Resource参照のLifetimeは、元のResource OwnerとPacket利用期間との関係で保証する。
6. **Renderer FrontendはApplicationが所有し、Sceneが必要なOperationでBorrowする。** SceneがRenderer Registry、Shader、VBO Manager等を個別所有することは要求しない。Sceneは自身がAcquire / ImportしたMesh Resource Reference Rightを管理し、Renderer Frontendが有効な間にReleaseする。Scene終了時に必要なReleaseを済ませてから共通Rendererを終了する順序を維持する。現時点でRenderer FrontendをScene Fieldとして長期Borrow保持することは確定しない。
7. **Scene全体で共通のResult Domainを使用する。** `sample_robot`、`stl_viewer`および各Scene内の専用構成Moduleでは`scene_result_t`を使用し、Sceneごとの同型Result Codeを重複定義しない。一方、独立した`model_framework`やEngine ModuleのResult Domainは維持し、Scene境界で明示的に変換する。
8. **Scene固有Configは原則としてSceneが構築する。** STL Viewerの`untextured_mesh_config_t`はApplicationで生成せず、`stl_viewer_create()`内で構築する。ApplicationはAsset Root等の共通の配置Policyを提供するが、STL Viewer固有のMaterial / Geometry指定を知る必要はない。
9. **共通Scene Interfaceは成立済みConcreteの共通契約から抽出し、`scene_context`でTop-level Sceneを管理する。** Sample RobotとSTL Viewerの独立実装を経た後、`create / destroy / update / draw / is_valid`を共通の`scene_vtable_t`に整理した。Concreteは共通vtableを直接実装し、Concrete専用のAdapter Layerは設けない。`scene_context_t`は選択中のScene種別、Concrete Instance、vtableを保持し、ApplicationへScene共通のLifecycle / Update / Draw入口を提供する。Concreteの対応付けは静的な`switch`で明示し、動的Scene Registryや汎用Scene Graphを導入しない。なお、Sample Robotのvtable接続は未完了である。
10. **`scene_context`の管理対象は一つのTop-level Sceneとする。** `SCENE_NONE`を正規の空状態とする。Scene切替では次のSceneの種別・共通入力を先に確認し、旧SceneをDestroyしてから新SceneをCreateする。旧Sceneの保持と新Sceneの同時生成によるtransactional replacementは現在の方針としない。新SceneのCreateが失敗した場合は、成立済みSceneを保持しない`SCENE_NONE`へ戻す。Scene内部での子Scene合成・Resource共有の設計は別Decision「Scene ContextをTop-level Sceneの実行境界とし、Scene内部の合成とResource共有を利用者へ委ねる」に従う。

### Current Responsibility / Ownership（2026-11-18時点）

```text
Application                                  [common execution / orchestration]
├── Platform System                         [owned]
├── Event System                            [owned]
├── Renderer Frontend                        [owned / borrowed by active Scene]
├── Application Frame State                 [owned / frame coordination]
├── Diagnostics                             [Application policy]
├── Asset Root / common path policy        [owned]
└── Scene Context                           [owned]
    ├── scene_list_t                        [selected Top-level Scene / SCENE_NONE]
    ├── Concrete Scene Instance             [owned / one active Scene]
    └── const scene_vtable_t*               [selected Concrete operations]

Current active example: STL Viewer          [Scene Context-owned Concrete]
├── STL Untextured Mesh                    [owned reference right]
├── Debug Axis Mesh × 3                    [owned reference rights]
├── Debug AABB Line Mesh                   [owned reference right]
├── Floor Grid Line Mesh                   [owned reference right]
├── Orbit Camera                           [owned]
├── Directional / Ambient Light            [owned values]
├── View / Projection Matrix               [scene-held values]
└── Render Packet                          [owned storage / per-frame contents]

Renderer Frontend                            [Engine draw / resource boundary]
└── Mesh + Draw Parameters / Packet         [does not interpret Scene / Robot semantics]
```

`scene_context`は各Concreteの内部Resource構成を知らず、共有Renderer FrontendはApplicationが所有する。STL ViewerのScene Context経由の描画は確認済み。Sample Robotも独立したSceneとして実装され、Model Resource Map、Robot Model 1 / 2、Floor Grid、Flight Camera、Light、Render Packetを自身の責務として管理するが、Scene Contextのvtable経由での実行は未対応である。

Scene ContextとScene内部の階層化は別概念である。Scene Contextが一つのTop-level Sceneを保持することは、そのSceneが複数の子Sceneや共有Resourceを内部管理することを禁止しない。

### Context / Discovery Process

#### ApplicationからScene固有の処理を取り除いた

従来、ApplicationはCamera Matrix、LightおよびRender Packetを直接管理し、Scene固有のPosture更新や描画要求の生成を個別APIで呼び出していた。Cameraの更新結果をApplication側へ戻してRenderer Stateを設定するため、ApplicationがSceneの内部構成と描画手順を知る必要があった。

Sample Robotの独立化では、Scene Module自身へCamera、Light、Render Packetと描画手順を移し、ApplicationはSceneのLifecycle APIを呼び出す側に整理した。これによりApplication側の実行経路は簡潔になり、各Sceneを作る開発者が、何を構築・更新・描画・解放する必要があるかが明確になった。

#### Scene側の実装負担も顕在化した

責務を移した結果、Sample Robot SceneのSource量は増え、Model ResourceのImport / Release、Camera操作、Render PacketのCount計算やRequest追加、Renderer State設定、失敗時Rollback等をScene開発者が組み立てる必要があることも明らかになった。

この負担はSceneへのOwnership移管を撤回する理由ではない。**責務のOwnerが誰か**と、**Ownerが使う共通Operationを誰が実装・提供するか**は異なる。2つ目のScene完成後、重複や実際の利用負担を観察し、Model FrameworkやEngineへ移すべき共通機構を判断する。

#### 共通抽象化は2種類のSceneを観察してから導入した

Sample Robotは複数個体とFlight Cameraを持つ一方、STL Viewerは単一STL表示とOrbit Cameraという異なる用途を持つ。Sample RobotだけからScene共通Interfaceを設計すると、RobotやFlight Camera固有の事情を一般Scene Contractへ混入させる可能性があった。

そのため、先に双方を独立して動作させ、共通性を実装から抽出する順序を採用した。2026-11-16にはSTL Viewerも独立Sceneとして動作確認でき、共通のLifecycleとRenderer Frontend Borrowを比較できる状態になった。

その後、Applicationから個々のSceneの選択・Lifecycle・Update / Drawの呼出しを分離するため、2026-11-17以降に`scene_context`と共通vtableを導入した。Scene ContextだけがConcreteを選択し、Concrete自身は共通vtableを直接実装する。AdapterやRegistryを追加せず、静的で追跡しやすいdispatchを採用した。STL ViewerのContext経由の描画を確認した一方、Sample Robotのvtable接続は後続の作業とする。

この順序は、未成熟な機能をApplication側で育て、成立した責務を抽出する既存Decisionと整合する。なお、共通Scene Interfaceが導入されたことは、直ちにEngineへ移設する判断を意味しない。

### Rationale

- Applicationを共通実行基盤のOrchestrationに集中させ、Sceneを追加するたびにApplicationへCamera / Light / Model固有Fieldや描画手順を増やさずに済む。
- Camera、Light、Model、Render Packetの利用PolicyとLifetimeを、実際にそれらを必要とするSceneへ対応させられる。
- `update`と`draw`の役割を分離し、Scene Stateの変更とRenderer向け描画準備・実行を区別できる。
- Model / Robot / SceneのDomain MeaningをRenderer Frontendへ漏らさず、EngineのMesh / Draw Parameter Boundaryを維持できる。
- Scene共通Result Domainにより、Scene内Moduleの重複したError Type / Converterを抑制できる。
- Scene固有ConfigをApplicationから排除し、Applicationが各DemoのAssetや描画条件を知る範囲を狭められる。
- Sample RobotとSTL Viewerの相違を観測してから共通vtableを抽出することで、推測に基づくInterfaceや不要な中間Moduleを固定せずに済む。
- Scene ContextにTop-level Sceneの切替とLifecycleを集め、Applicationの実行経路からConcrete選択分岐を分離できる。
- Adapterや動的Registryを設けず、Concrete選択と呼出し経路をSourceから明示的に追跡できる。
- Scene開発者の負担を実装によって把握でき、共通化やEngine側API改善の対象を具体的に選べる。

### Considered / Rejected or Deferred Alternatives

- **Camera / Light / Render Packetを引き続きApplicationへ集約する。** Sceneごとの構成にApplicationが依存し、Scene追加のたびにApplicationのFieldと処理分岐が増えるため採用しない。
- **Scene固有の描画処理をApplicationが個別に組み立てる。** Model / Posture / Camera / Light / Render Packetの知識がScene境界から漏れるため採用しない。
- **Sample Robotだけを基準にScene vtableや共通Managerを直ちに導入する。** 当初はOrbit Cameraを持つSTL Viewerが未成立だったため延期した。2つのConcreteを比較した後、共通Lifecycleの必要性が明確になったため共通vtableは採用した。当時の保留は、vtableそのものを否定したのではなく導入時期を判断したものである。
- **ConcreteごとにAdapterを置いて共通vtableへ変換する。** Concrete側で共通Interfaceを直接実装すればよく、Forwarding専用ModuleとそのLifecycleを増やす必要がない。
- **動的なScene Registryや汎用Scene GraphをScene Contextへ導入する。** 現在必要なConcrete選択は静的な`switch`で表現でき、階層・共有Resourceの管理はScene利用者が独自に構成できる。
- **Scene実装の重複を見つけた時点で、共通Helperを全面的にEngineへ移す。** 単一Sceneの利用経験からEngine APIを固定することを避け、両Scene完成後に具体的な共通処理とOwnershipを確認する。
- **SceneごとのResult Domainを維持する。** 現在のScene専用Module群では区別の利益に比べてType / Converterの重複が大きく、Scene共通の`scene_result_t`を採用した。

### Consequences / Current Implementation

- Sample Robotは`sample_robot_demo`から`sample_robot`へ改名し、Scene Lifecycleを`sample_robot_create / destroy / update / draw`へ整理した。
- 旧`sample_robot`機体個体Moduleは`sample_robot_model`へ改名し、Sceneの`sample_robot_t`が複数の`sample_robot_model_t`を所有する。機体個体のPosture / Transform TreeとScene全体の責務を区別する。
- Sample Robot Sceneの正常描画はユーザーによって確認された。一方、Cameraの全操作、異常系、Cleanup全経路について同程度の実行検証が済んでいるとは扱わない。
- STL ViewerのConfigは`stl_viewer_create()`内部へ配置し、Orbit Camera、Light、Render Packet、Mesh Reference RightをSceneが管理する構成にした。`create / destroy / update / draw`の4操作と正常描画を確認した。これは異常系・全Cleanup経路の検証完了を意味しない。Camera初期配置と補助Geometryの個別Decisionは2026-11-16付で別記する。
- Sample Robotの`draw`ではRenderer Frontendの`untextured_mesh_render_update`および`line_mesh_render_update`を実行する。これらはScene Stateそのものではなく描画用Renderer Stateを更新するOperationであり、`update`ではなく`draw`に置く。
- Frame Stateの`projection_dirty` / `view_dirty`をRendererへ伝搬する旧Application経路はSample Robotで不要になった。Scene固有CameraのOwnership移管に伴い、未使用の`application_flight_camera` Wrapperは2026-11-17のRefactoringで削除した。Frame Stateの残存Field整理は別途判断する。
- Scene Contextは現在のScene種別・Concrete Instance・共通vtableを保持し、`SCENE_NONE`を正規状態として扱う。`scene_context_change_scene()`は旧SceneをDestroyした後で新SceneをCreateする。切替のPreflightで検出可能な入力不正は旧Sceneの破棄前にRejectする。
- STL ViewerはScene Context経由の共通vtableで正常描画を確認した。Sample Robotのvtable接続は未完了であり、Scene切替全体の動作検証やFailure Injectionまで完了したとは扱わない。
- Scene ContextのDestroy / Validatorに関する未修正箇所は後続のSource Review対象として扱う。Design Decisionの確定と実装・異常系検証の完了を混同しない。
- Resource Packetの内部Buffer管理、RobotのDraw Request生成共通化、SceneがBorrowするRenderer Frontendの保持方法、`destroy`の`void`戻り値やFailure Handling、Validatorの再設計等は、このDecisionでは結論を出さない。
- Cleanup時に`DATA_CORRUPTED`を検出した場合は以後のResource解放を行わない。`DATA_CORRUPTED`以外の失敗では、後続Resource解放を継続するという現在のSample Robotでの方針を維持する。`destroy` APIのError Propagationの具体的な再設計は後続Taskとする。

### Revisit Conditions

- 共通vtableのLifecycle / API Contractが、Sample Robotへの横展開や新しいConcreteの追加で実際に不自然となった場合。
- 複数のTop-level SceneをContext自身が同時に保持・実行する必要が明確になり、ユーザー定義の親Sceneによる合成だけでは要件を満たせない場合。
- Scene Contextの静的なConcrete選択では対処できない、Runtimeでの動的Scene登録等の具体的要求が発生した場合。
- Scene実装のResource Import / Release、Packet構築、Renderer設定等に重複や変更コストが顕在化した場合。
- Render Packet / Renderer FrontendのLifetimeやDraw Orderingが新しいScene用途で問題となった場合。
- Camera / Lightの複数化、Scene外の共有、Scene間継承等の具体的要件が生じた場合。

### Related Decisions / Documents

- 2026-09-07「Camera identityはRegistry、active selectionとkeybinding policyはApplicationが所有する」（2026-11-13 Update）
- 2026-09-12「Application↔Engineの当面の論理boundaryをapplication.h/.cとする」
- 2026-09-13「Application Frame Stateをframe-local coordination stateとする」（2026-11-13 Update）
- 2026-10-14「Ambient LightとDirectional Lightを独立したLight Valueとして扱う」（2026-11-13 Update）
- 2026-10-16「Render PacketをShader別Draw Collectionとし、Model連携を先に検証してからOrchestrationを抽出する」（2026-11-13 Update）
- 2026-10-25「Renderer FrontendをRenderer SubsystemのOwnership Rootとし、Modelの所有をApplication / Sceneへ分離する」
- 2026-10-30「Model Assembly Configを『組立図』、Resource Mapを『製造準備済みの共有定義』、Robotを『個別の実機』とする」（2026-11-13 Update）
- 2026-11-02「Model Frameworkを製造業のAssembly概念を主軸に構成し、Scene固有の表示責務から分離する」
- 2026-11-16「STL ViewerのCamera初期配置をAABBから導出し、配置PolicyをSceneが所有する」
- 2026-11-16「STL Viewerの補助GeometryをScene固有Resourceとして構築し、表示をRender Packetで制御する」
- 2026-11-18「交換可能性が必要な境界に実装選択の抽象化を限定し、Engine内部はConcreteを直接接続する」
- 2026-11-18「Scene ContextをTop-level Sceneの実行境界とし、Scene内部の合成とResource共有を利用者へ委ねる」
- `glce_near_term_todo.md` — 両Sceneの共通化検討と残るRefactoringを扱う
- `validation_policy.md` — `DATA_CORRUPTED` / Cleanup / Fail-stopの一般Policyの正本



---

## Decision: STL ViewerのCamera初期配置をAABBから導出し、配置PolicyをSceneが所有する

**Status:** Accepted / Initial Implementation Verified  
**Date:** 2026-11-16  
**Scope:** STL Viewer / Camera Framing / Orbit Camera / AABB / Viewing Frustum / Scene Policy

### Decision

STL Viewerの初期Camera配置は、読み込んだSTL MeshのLocal AABBからSceneが算出する。Cameraの初期配置Policyと、与えられたTarget / Distanceに従ってCamera Stateを成立させるMechanismを分離する。

- STL ViewerはMesh Import後にLocal AABBを取得し、Camera初期配置用のPrivate HelperでTarget、Distance、Near / Far Clipを導出する。
- 初期TargetはAABB中心とし、初期Model MatrixはIdentityを使用する。
- Camera Framing用のBounding Radiusは、AABBの対角線長の半分から算出する。これはAABB中心から8頂点への距離が等しいことを利用した外接球の半径であり、8頂点の列挙や独立したSphere Resource生成を必要としない。
- 初期DistanceはBounding RadiusとFOVから導出し、モデル全体が画角に収まるように余白を設定する。
- Near / Far Clipも初期DistanceとBounding Radiusから導出し、初期表示に必要な奥行き範囲に余白を持たせる。
- `orbit_camera_create()`は初期Targetと初期Distanceを受け取る。`orbit_camera`はSTL / AABB / Geometry Resourceの存在を認識せず、渡されたCamera Parameterに従って自身のStateを構築する。
- 現時点のSTL ViewerではVertical FOVを45度の固定値とし、初期DistanceはVertical FOVを使って計算する。AspectはPerspective Projectionに渡すが、初期DistanceのFraming式には使用しない。

現在の具体的な初期配置計算は、AABBの各辺長を`Lx`, `Ly`, `Lz`、Bounding Radiusを`r`、Camera Distanceを`d`とすると、概念的に以下である。

```text
Target = AABB.min + (AABB.max - AABB.min) / 2
r      = sqrt(Lx² + Ly² + Lz²) / 2
d      = 1.2 * r / sin(FOVy / 2)
near   = max(0.01 * r, d - 1.5 * r)
far    = d + 1.5 * r
```

`1.2`、`1.5`、`0.01`は現在の表示上の調整係数であり、Engine-wideな固定Contractとはしない。Angleは三角関数へ渡す際にRadianへ変換する。

### Context

従来のOrbit Cameraは、初期TargetをWorld Origin、初期Distanceを固定値とするため、原点からずれたSTLやサイズの異なるSTLでは、初期表示の構図がモデルに合わなかった。

一方、Orbit Camera自身にAABBやSTL Resourceを渡してFramingを任せると、汎用のConcrete CameraがScene / Geometry固有の情報に依存する。STL Viewerには、読み込んだMeshのAABBという配置判断に必要な情報が既に存在する。

そこで、STL Viewerが初期配置を計算し、Orbit Cameraには配置済みの値を渡す方式を採用した。

Framingの距離計算は、CameraからBounding Sphereに引いた接線と半径が直交することに基づく。視野の半画角を`α`とすれば、`sin(α) = r / d`となるため、`d = r / sin(α)`で球全体が画角内に収まる距離を得られる。球中心を通る平面上の断面だけを対象にする`tan`による計算とは目的が異なる。

初期配置の実装後、STL Viewerの描画・操作を実際に確認し、固定値を使用した場合よりモデルが見やすい初期構図を得られた。

### Rationale

- Modelの位置・寸法に応じた初期表示を、Scene内の情報だけから決定できる。
- `orbit_camera`にSTL / AABB / Resource Manager等のScene固有Dependencyを追加せずに済む。
- FramingのPolicyとCameraの姿勢・Projection生成Mechanismを分離できる。
- AABBの対角線長から外接球半径を計算でき、Sphere Resourceや共通Moduleを新設する必要がない。
- FOVを固定することで、モデルサイズに応じてDistanceを変更するという役割が明確になる。
- Near / Far Clipの初期値をモデルサイズに応じて設定でき、無関係な固定の奥行き範囲に依存しなくて済む。

### Considered / Rejected or Deferred Alternatives

- **Orbit CameraにAABBを渡し、初期Framingを内部で計算する。** CameraへScene / Geometry固有の意味を持ち込むため採用しない。
- **AABBの全頂点を列挙してTargetからの最遠距離を求める。** TargetがAABB中心である限り全頂点までの距離が等しく、対角線長の半分で同じ値を取得できるため不要とした。
- **`geometry_primitive`へAABBのBounding Radius取得APIを追加する。** 複数Moduleからの具体的な利用要求が生じるまで共通化を見送る。
- **固定Cameraを使い、モデルのModel Matrixを回転させるViewerへ変更する。** Debug Axisを描画することで現行Orbit Cameraの操作軸が視覚的に分かり、当初の違和感が解消されたため、現段階では移行を保留する。
- **Aspectを反映し、水平・垂直の狭い方のFOVで初期Distanceを算出する。** 縦長WindowでのFramingには有効だが、現時点ではVertical FOVのみを使う実装を維持する。
- **Zoom操作に応じてNear / Far Clipを逐次再計算する。** 現時点では初期配置計算のみを実装し、動的なClip更新は別Workで扱う。

### Consequences / Current Implementation

- `stl_viewer_create()`はSTL ImportとLocal AABB取得を行った後、初期Camera Parameterを算出して`orbit_camera_create()`を呼ぶ。
- `initial_camera_parameter_initialize()`はTarget / Distance / Near / Far Clipを算出するScene-private Helperとなる。
- `orbit_camera_create()`は初期Target / Distanceを受け取るConstructorとなり、初期値を固定しない。
- `stl_viewer_t`は初期Near / Far Clipを保持し、現在のWindow Resize処理で使用する。
- 現行FramingはInitial Displayに対するものであり、Windowを縦長にResizeした場合の再Framingや、Zoom中のClipping回避を保証しない。
- Camera Framingの共通化は要求しない。別Sceneで具体的な再利用要求が生じた段階で検討する。

### Revisit Conditions

- 縦長WindowへのResize等で初期FramingのAspect非対応が実際の問題になった場合。
- Zoom等のCamera操作によってNear / Far Clipが表示を阻害する場合。
- 複数Sceneで同一のFraming計算とAPI Contractが必要になった場合。
- 固定CameraとModel Matrix操作への移行を正当化する表示・操作上の要件が生じた場合。

### Related Decisions / Documents

- 2026-09-07「`camera_t`はinternal primitiveとしgeneric Camera abstractionを先行導入しない」
- 2026-11-13「SceneをApplication固有Stateと描画処理のOwnerとし、Applicationを実行基盤のOrchestratorとする」（2026-11-16 Update）
- `glce_near_term_todo.md`

---

## Decision: STL Viewerの補助GeometryをScene固有Resourceとして構築し、表示をRender Packetで制御する

**Status:** Accepted / Initial Implementation Verified  
**Date:** 2026-11-16  
**Scope:** STL Viewer / Debug Geometry / Floor Grid / Model Matrix / Render Packet / Scene Ownership

### Decision

STL Viewerは表示対象のSTL Meshに加え、空間的な配置と座標系を理解するための補助GeometryをScene自身のResourceとして構築・管理する。

- **Debug AABB**：読み込んだSTL MeshのLocal AABBをLine Meshとして可視化する。STL本体と同じModel Matrixを適用する。
- **Debug Axis**：モデルのLocal Coordinate OriginからX / Y / Z軸を矢印形状で可視化する。STL本体と同じModel Matrixを適用する。軸の長さ・太さはLocal AABBの寸法から比例計算するが、軸の起点をAABB中心へ移動しない。
- **Floor Grid**：モデルを空間内で把握するためのXY平面上のGridを生成する。Gridの水平範囲は主にAABBのXY方向の寸法・中心から求め、高さはAABBのZ方向の最小値に合わせる。

**Floor Gridには、STL本体およびDebug AABB / Debug Axisとは独立したModel Matrixを保持する。**

これは、現在のOrbit Camera方式では両者のMatrixがIdentityであっても、将来的に**Cameraを固定し、表示対象モデルのModel Matrixを回転させる操作方式へ変更する可能性を残すため**である。その場合でも、Debug Axis / Debug AABBはモデルに追従させ、Floor Gridは独立して床の基準を保てる構造にする。現時点で操作方式の変更を決定したものではない。

Debug表示はSceneが描画要求を組み立てる時点で制御する。`D`キーでDebug表示を切り替える場合、Debug AABB / Debug AxisのRender PacketへのDraw Request登録を切り替え、STL本体とFloor Gridは常時描画する。Debug表示のON / OFFに応じてMesh ResourceをImport / Releaseし直さない。

### Context / Discovery

STL Viewerの補助描画を固定寸法で構築していた段階では、STLのサイズが変わるとGridやAxisの大きさが不自然になる可能性があった。また、Orbit Cameraを回転させる操作に違和感があり、固定Cameraとモデル側Model Matrixの回転方式への変更を検討した。

そこでSTLのLocal AABBを用いてFloor Grid / Debug Axisの寸法を調整し、Local Coordinate Originを示すDebug Axisを表示した。

実際の描画結果を確認すると、操作対象の座標軸が見えることでOrbit Cameraの挙動が理解しやすくなり、当初感じていた違和感が解消された。このため、Camera操作方式そのものを直ちに変更する必要はないと判断した。

また、Floor Gridの外周4辺が必ず描画されない現象は、現在のGrid Generatorが指定範囲内にある原点基準のStep整数倍位置に格子線を生成する仕様によるものである。現段階では利用上の問題となっていないため、外周を保証する仕様への変更は見送る。

### Rationale

- Debug AABB、Debug Axis、Floor Gridの表示目的とModel Matrixの追従範囲を区別できる。
- Debug AxisはLocal Coordinate Frameの可視化であり、Bounding Boxの中心を新たな原点として誤認させない。
- Floor Gridを独立したModel Matrixで扱うことで、将来モデル側を回転させる方式へ移行しても床をモデルと一緒に回転させずに済む。
- ResourceのLifetimeとVisible / Hiddenの表示状態を分離できる。
- Scene固有のDebug表示PolicyをRenderer Frontendへ流入させず、RendererへはMesh + MatrixによるDraw Requestだけを渡せる。
- Debug Axisの可視化によって操作理解が改善されたという実機評価を、将来のCamera方式検討でも参照できる。

### Validation / Boundary Considerations

`aabb_3d_t`としてのValid Stateと、補助Geometryを生成できる寸法条件を区別する。ある軸、あるいは全軸で`min == max`となるAABBを、それだけでAABB ModuleのCanonical Invalidityとはしない。

Floor Gridの生成ではXY方向の代表寸法、Debug Axisの生成ではXYZ方向の代表寸法がそれぞれ正であることが必要となる。これらはAABB一般のValidityではなく、それぞれのGeometry生成Operation固有の成立条件としてScene-private Helperが判定する。

### Considered / Rejected or Deferred Alternatives

- **Floor GridへSTL本体と共通のModel Matrixを適用する。** 現状はIdentityで動作するが、将来モデルMatrixを回転させる方式に変更した場合、床も一緒に回転するため採用しない。
- **Orbit Cameraを直ちに廃止し、モデル側のModel Matrixを操作する。** Debug Axisの表示によって操作上の違和感が解消したため見送る。
- **Grid Generatorで指定矩形の外周4辺を常に保証する。** 格子線の生成範囲と閉じた外枠の描画は別のSemanticsであり、現在のGeneratorの契約を変更する必要性が明確ではないため保留する。
- **Debug表示切り替えのたびにMesh Resourceを生成・解放する。** Visibilityだけの変更にResource Lifecycleを連動させる必要がないため採用しない。
- **補助Geometryの寸法条件をAABB ModuleのCanonical Validatorへ組み込む。** AABBの幾何学的なValidityとGeometry生成OperationのFeasibilityを混同するため採用しない。

### Consequences / Current Implementation

- STL ViewerはDebug Axis Mesh 3本、Debug AABB Line Mesh、Floor Grid Line MeshのReference Rightを管理する。
- STL Mesh / Debug Axis / Debug AABBのDraw Requestには共通のModel Matrixを使用し、Floor Gridは独立したModel Matrixを使用する。
- Floor GridとSTL本体はDebug表示の状態に依存せず描画し、Debug Axis / Debug AABBのみRender Packet登録を切り替える。
- Grid Generatorの外周線保証は変更しない。外枠が必要になった場合、Generatorの範囲Semanticsおよび外枠追加の方法を別途検討する。
- Debug AABB生成Helperは元MeshからLocal AABBを取得してよい。取得の重複を解消するためだけに、現在のHelperの責務変更を要求しない。

### Revisit Conditions

- Viewerを固定Camera + Model Matrix操作方式へ移行する具体的な必要性が生じた場合。
- 補助Geometryがモデル以外のCoordinate Spaceへ追従すべき用途が発生した場合。
- Floor Gridの外枠やGrid Origin / Step / Rangeについて新たな表示Contractが必要になった場合。
- 補助Geometryの種類が増え、Scene-private Helperでは管理が困難になった場合。

### Related Decisions / Documents

- 2026-11-13「SceneをApplication固有Stateと描画処理のOwnerとし、Applicationを実行基盤のOrchestratorとする」（2026-11-16 Update）
- 2026-11-16「STL ViewerのCamera初期配置をAABBから導出し、配置PolicyをSceneが所有する」
- 2026-10-16「Render PacketをShader別Draw Collectionとし、Model連携を先に検証してからOrchestrationを抽出する」
- `glce_near_term_todo.md`

---

## Decision: 交換可能性が必要な境界に実装選択の抽象化を限定し、Engine内部はConcreteを直接接続する

**Status:** Accepted  
**Date:** 2026-11-18  
**Scope:** GLCE-wide Architecture / Polymorphism / Platform / Renderer Backend / Scene / Vertical Slice / Human–AI Collaboration

### Decision

GLCEは、**実装の交換可能性が具体的な設計上の要求となる境界**に、vtable等の実装選択を伴う抽象化を配置する。現在その代表となるのは次の3か所である。

```text
Application-specific behavior
          ↓
Scene Interface                 利用者が構築するSceneの違いを受け入れる
          ↓
Application / Engine modules    明示的なConcrete同士の依存と処理
          ↓
Renderer Backend Interface      Graphics APIの違いを吸収する
Platform Interface              OS / Window Systemの違いを吸収する
```

- **Scene:** Applicationごとに異なる処理・状態・描画構成を、共通のScene Lifecycle / Update / Drawから実行できるようにする。
- **Renderer Backend:** 異なるGraphics APIやBackend実装を、Rendererの上位処理から切り離す。
- **Platform:** OS / Window System等の環境差を、Platformより上位の処理から切り離す。

これらの境界の間にあるGLCE内部では、**将来の実装差し替えだけを理由として汎用vtable、Strategy、Type Erasure、Plugin Registry等を先行導入しない**。具体的なModuleの公開APIとContractを通じて、依存先と実行経路を明示することを基本とする。

本Decisionが制限するのは、主として**複数Concreteの選択・置換を目的とした多態的抽象化**である。Module Boundary、Encapsulation、Opaque Type、共通データ型、Stateless Utility、必要な共通Service等の利用を否定しない。また、明確な実需要がある内部境界に、後から多態的抽象化を導入することも禁止しない。

### Context / Design Philosophy

GLCEは、汎用ゲームエンジンの機能を網羅することよりも、利用者がシステムの構造と実行動作を把握し、必要な部分を自身で制御できることを重視する。産業機械、CAD、Model Visualization、工学シミュレーション等では、対象の構造やLifecycleが用途固有の明確な意味を持つ場合がある。その意味を汎用Frameworkの管理構造へ無条件に押し込むと、実際の工学モデルとSoftware内部の管理構造が乖離し得る。

従来からRenderer BackendとPlatformには外部環境の差異を吸収する明確な理由があった。Sceneについても、Application固有の処理を共通の実行基盤から呼ぶために、独立したConcreteを確認した後で共通Interfaceを導入した。

一方、Engine内部を多数の交換可能なInterfaceで分割すると、Concreteの選択、間接呼出し、Runtime State、Dependencyを追跡するための情報が増える。現在具体的な差し替え要求のない場所では、この追加の間接性よりも、直接的な依存関係とModule Contractの明確さを優先する。

さらにGLCEでは、AIを設計議論、Code Review、変更影響の探索、推奨コードの生成、Documentation更新に利用する。AIが全Codebaseの暗黙の関係を正確に推測することへ依存するより、個別Moduleの責務、依存方向、Ownership、Lifecycle、Result Contractが明示された構造を選ぶ方が、AIと人間の双方が検討しやすいと考える。

これはAIによるReview精度の定量的な改善が実証されたという主張ではなく、**AIとの協働を考慮したArchitectureの設計目標**である。

### Rationale

- **Understandability（理解可能性）:** 処理の入口から具体的な実装まで、実行経路を追跡しやすい。
- **Controllability（制御可能性）:** 何を、どこで、どの順序で生成・更新・破棄するかを、明確なOwnerが判断できる。
- **Predictability（予測可能性）:** Runtimeで選ばれるConcreteや暗黙のState Transitionを必要以上に増やさず、動作を推測しやすくする。
- Vertical Sliceの独立性を維持し、兄弟Module間の依存や変更波及を抑える。
- モジュールの契約を中心に、局所的なCode Reviewや変更影響の評価を行える。
- AIへの入力として、特定Moduleとその依存先のContractを切り出しやすくする。
- 抽象化が実際に必要となったときに、要求を確認してからInterfaceを設計できる。

この方針は、**抽象化の数を少なくすること自体を目的としない**。重視するのは、問題領域の本質的な複雑さを正しく表現し、実装方式による不要な複雑さを持ち込まないことである。Contractの明確化、Validation、Ownershipの整備等によるCode量の増加は、この目的と矛盾しない。

### Considered / Rejected Alternatives

- **Engine内部のすべての主要Moduleへ共通vtable / Plugin Interfaceを導入する。** Runtimeで差し替える具体的要求がない場合、追跡する間接性とInterface管理の負担が増えるため先行導入しない。
- **将来の拡張性だけを理由に、実装が一つしかないModuleもStrategy / Type Erasureへ変換する。** 交換対象が未確定の段階でContractを固定することになるため採用しない。
- **逆に、抽象化そのものを一切使用しない。** Scene、Renderer Backend、Platformには異なるConcreteを共通境界から扱う現実の要求があり、抽象化を排除することが目的ではない。
- **同じ処理は重複の有無だけを基準に必ず共通化する。** 共有Moduleが兄弟Slice間の結合や広範な変更波及を生む場合がある。共通化の価値は実際の責務、Contract、変更コストで判断する。

### Consequences

- 新しい汎用Interfaceを導入する際は、交換対象、選択タイミング、Owner、Lifecycle、既存Concreteとの差異を説明できることを重視する。
- Engine内部の直接的なModule依存を、それだけで設計上の欠点とは扱わない。
- Scene / Platform / Renderer Backendの多態性と、内部のModule Boundary / Encapsulationを混同しない。
- AI向けDocumentationでは、抽象化の存在だけでなく、Concreteの選択位置、Ownership、依存方向、実行経路の理由を復元できるようにする。
- AIの生成・Review結果が正しいことをArchitectureのみから保証するものではなく、Source Review、Build / Runtime、必要なValidationで確認する。

### Revisit Conditions

- Engine内部で複数のConcreteを切り替える具体的な要求が生じた場合。
- 直接的なDependencyによる変更波及が実際に大きくなり、共通Interfaceの方が全体の複雑さを下げられる場合。
- Asset / Pluginの動的ロード、外部拡張、複数Backendの同時利用等によって、現在の境界では要求を表現できなくなった場合。
- 工学用途やAI協働の実測・利用経験により、理解可能性・制御可能性のために異なる抽象化配置が合理的と分かった場合。

### Related Decisions / Documents

- 2026-09-07「`camera_t`はinternal primitiveとしgeneric Camera abstractionを先行導入しない」
- 2026-09-12「Application↔Engineの当面の論理boundaryをapplication.h/.cとする」
- 2026-11-13「SceneをApplication固有Stateと描画処理のOwnerとし、Applicationを実行基盤のOrchestratorとする」（2026-11-18 Update）
- 2026-11-18「Scene ContextをTop-level Sceneの実行境界とし、Scene内部の合成とResource共有を利用者へ委ねる」
- `boundary_model.md`
- `coding_style.md`

---

## Decision: Scene ContextをTop-level Sceneの実行境界とし、Scene内部の合成とResource共有を利用者へ委ねる

**Status:** Accepted / Scene Context導入済み（STL Viewer接続・描画確認済み、Sample Robot vtable接続は未完了）  
**Date:** 2026-11-18  
**Scope:** Scene Architecture / Composition / Scene Context / Ownership / Resource Sharing / Lifetime / Application Policy

### Decision

`scene_context`は**一つのTop-level Sceneを選択・保持し、そのLifecycleとUpdate / Drawを実行する境界**とする。`scene_context`はScene内部の構成を認識しない。

`scene_context_t`は現在のScene種別、Concrete InstanceへのPointer、共通`scene_vtable_t`を保持する。`SCENE_NONE`を正規の空状態とする。Concrete選択は明示的な`switch`と各Concreteが直接実装するvtableで成立させる。Concrete Adapter、動的Scene Registry、汎用Scene Graph、共有Resource専用のScene Managerは設けない。

Sceneの内部に、別のScene、Model、Resource、Controller、Application固有のManager等をどのように組み合わせるかは、**Sceneを実装する利用者自身が決める**。子Sceneは、必ずしもScene Contextへ個別登録する必要がなく、親Sceneから通常のC APIでCreate / Update / Draw / Destroyしてよい。共通vtableの利用を子Sceneへ強制しない。

例えばScene AとScene BでResourceを共有する場合、利用者がScene CをTop-level Sceneとして設計し、Scene CにShared ResourceとScene A / Bを所有または適切に管理させられる。

```text
Scene Context
    └── Scene C                           [Top-level Scene / owner]
          ├── Shared Resource             [owner: C]
          ├── Scene A                     [created / destroyed by C]
          │     └── borrows Shared Resource
          └── Scene B                     [created / destroyed by C]
                └── borrows Shared Resource
```

この構成では、Scene AとScene Bの生成順序、同時存在、Update / Drawの実行順序、Destroyの時期、Shared Resourceの解放順序等をScene Cの開発者が定める。Cは共有Resourceを参照するConsumerの利用終了後にResourceを解放するなど、必要なLifetime Contractを自ら成立させる。

**Scene間の共有や合成はサポート対象外なのではなく、Scene Systemが共有方法と合成方法を規定しない**という判断である。

### Context / Design Philosophy

汎用ゲームエンジンでは、多数のSceneやEntityの管理、Streaming、Asset Cache、非同期Load、共有ResourceのReference Counting等をScene Managerへ統合する設計も考えられる。

しかしGLCEが想定する産業機械、CAD、可視化、工学シミュレーション等では、対象のModel構造や運転・表示Modeが用途固有であり、汎用Scene Managerによる複雑な管理が必ずしも必要ではない。利用者が自身の問題領域を最もよく理解している場合、必要なOwnerやLifetimeを利用者自身が明示する方が構造を把握しやすい。

Scene AからScene Bへの切替時にResourceを共有する問題についても、Scene Contextが両者を直接切り替えることを前提にする必要はない。共通OwnerとなるScene CをScene Contextへ保持させ、その内部でA / Bと共有Resourceを管理すれば、Scene Contextの単一Top-level Sceneという契約を変更せずに成立させられる。

これは共有ResourceのLifetime Contractが不要になるという意味ではない。**そのContractのOwnerがScene Contextではなく、利用者が構築したScene Cになる**という責務分担である。

### Rationale

- Scene Contextの責務をTop-level Sceneの選択・Lifecycle・Update / Drawに限定できる。
- 単純な用途へScene Tree、共有Resource Registry、Reference Counting等の状態管理を持ち込まずに済む。
- Sceneの階層、同時実行、共有方法を、用途固有の意味に合わせて構築できる。
- Shared ResourceのOwnerとConsumerの関係を、利用者が直接把握・制御できる。
- 工学的なModelや運転Modeの構造を、汎用Framework上の管理構造へ無理に変換せずに済む。
- Scene Contextが子Sceneの存在や共有Resourceの内部構造を知らないため、SceneごとのVertical Slice独立性を維持しやすい。
- Scene内部の複雑さを、それを必要とする利用者自身が所有し、Engineは共通実行契約だけを提供できる。

### Considered / Rejected Alternatives

- **Scene Contextへ階層型Scene Graphと子Scene Lifecycleを組み込む。** 現在のTop-level Scene実行という責務を超え、親子関係や内部構造を一律に規定するため採用しない。
- **Scene間でResourceを共有するための汎用Scene ManagerをEngine側へ新設する。** 利用者が共通OwnerとなるSceneを設計すれば表現できる用途に対し、共通管理Stateを増やす必要はない。
- **Scene Contextが同時に複数のTop-level Sceneを所有し、その間で共有Resourceを管理する。** 現時点でその所有形態をContext自身に要求する具体的な用途は確認されていない。複数Sceneの合成はまず利用者定義の親Sceneへ委ねる。
- **子SceneにもScene Contextのvtable / Registryへの登録を必須化する。** Scene内部の構成と呼出し方法を不必要に制約するため採用しない。
- **共有を一切認めず、各SceneへResourceの複製を強制する。** Resource共有を禁止する判断ではない。明示的なOwner / Borrow / Lifetime Contractに従った共有を許容する。

### Consequences / Implementation Boundary

- Scene Contextは内部Scene Treeや共有Resourceの参照関係を追跡しない。
- Scene間共有のためにScene Context自身へ特別なResource Lifetime延長機能を追加しない。
- Top-level Scene切替の既定動作は、旧SceneのDestroyを完了させてから次SceneをCreateする。前のSceneとの共有が必要な場合は、共通OwnerであるTop-level Sceneの内部に共有範囲を置くなど、利用者が構成する。
- Sceneの内部に保持するResourceのOwnershipとBorrowの安全性は、そのSceneの公開Contract・内部Contractで定義する。
- Scene Contextが提供する機能を利用せず、Scene内部で複数の独立した構成要素を組み立てることを許容する。
- STL ViewerのScene Context経由での正常描画は確認済み。Sample Robotのvtable対応、全Scene切替経路、異常系等は別途実装・検証する。本Decisionはそれらの検証完了を宣言するものではない。

### Revisit Conditions

- 利用者定義の親Sceneによる合成では表現できず、Scene Context自身による複数Top-level Sceneの同時管理が明確に必要となった場合。
- 複数の独立したTop-level Owner間でResource Lifetimeを統括することが必要となり、現在の明示的なOwner配置では要求を満たせない場合。
- Runtime Scene Loading、Hot Reload、Streaming、外部Plugin管理等の具体的要求が生じ、静的なTop-level Scene選択を変更する必要が生じた場合。
- 実際の工学用途でScene内部の合成を繰り返し実装した結果、共通Frameworkを提供した方が構造の理解可能性と実装負担をともに改善できると確認された場合。

### Related Decisions / Documents

- 2026-11-13「SceneをApplication固有Stateと描画処理のOwnerとし、Applicationを実行基盤のOrchestratorとする」（2026-11-18 Update）
- 2026-11-18「交換可能性が必要な境界に実装選択の抽象化を限定し、Engine内部はConcreteを直接接続する」
- 2026-11-02「Model Frameworkを製造業のAssembly概念を主軸に構成し、Scene固有の表示責務から分離する」
- `boundary_model.md`
- `validation_policy.md`

---

---

## Decision: Event Integration Architecture — Event Systemの撤去

**Status:** Accepted  
**Date:** 2026-11-19  
**Scope:** Event Integration / Platform System / Application / Responsibility Boundary  
**Supersedes:** 2026-09-13「外部event ingressはSource Event ViewからEngine Event Systemへ集約する」の統合構造

### 背景・設計判断

従来のGLCEでは、Platform Systemが取得したイベントをEngine Event Systemへ渡し、Engine Event Systemが複数Event Sourceを統合してApplicationへ提供する構造を採用していた。

しかし、将来統合することが想定されるEvent Sourceの多くは、Application固有のものである。

そのため、Application固有のイベントまで統合する仕組みをEngine側に保有することは、ApplicationとEngineの責務境界として適切ではないと判断した。

### 決定

独立したEngine Event Systemを撤去し、イベント統合の責務をApplication側へ移す。

- Platform SystemはOSおよびPlatform由来のイベントを取得・管理し、Platform Event Viewとして提供する。
- Applicationは必要なEvent Sourceから情報を取得し、イベントの統合と各Consumerへの提供を担当する。
- 現在のEvent SourceはPlatform Systemのみであるため、Applicationは`platform_event_view_t`をそのままBorrowして利用する。

### 維持する設計

GLFW BackendによるSnapshot差分方式は維持する。

Platform Systemは現在状態と前回状態の差分からWindow / Keyboard / Mouse Eventを生成し、Backendが保有するEvent StorageへのViewを提供する。

Event ViewのOwnershipはPlatform System側にあり、Applicationへ移転しない。

### 将来の拡張

Application固有のEvent Sourceが追加された場合は、Application側に必要な統合処理を追加する。

統合の方式、Event Representation、順序、Storage、Lifetime等については、具体的な要求に基づいて決定する。

Engine側には、Application固有Event Sourceの統合を目的とする汎用Event Systemを設けない。

### 以前の設計との関係

旧Engine Event Systemによるイベント統合構造は、本決定によって廃止する。

Snapshot差分によるPlatform Event生成方式は引き続き採用する。

### Related Documents

- `glce_near_term_todo.md`
- `glce_renderer_resource_model_workplan.md`
- `glce/include/engine/systems/platform_system/platform_system.h`
- `glce/application/application.c`

---

## Decision: Phong MaterialをMesh固有の名称ドメインから分離する

**Status:** Accepted / Material関連名称の変更は実装済み  
**Date:** 2026-11-24  
**Scope:** Renderer / Material / Naming / Resource Representation / Mesh Vertical Slice  
**Updates:** 2026-10-09「Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する」のMaterial名称・表現上の位置づけ

### Decision

`ambient`、`diffuse`、`specular`、`shininess`で構成するPhong系反射特性を、Untextured Mesh固有のMaterialではなく、描画Meshの種類から独立した**`phong_material_t`**として表現する。

関連するMaterial Resource操作の名称も次のとおり整理する。

| 旧名称 | 新名称 |
|---|---|
| `untextured_mesh_material` / `untextured_material`に由来するMaterial型 | `phong_material_t` |
| Untextured Mesh固有名のMaterial Registry | `phong_material_registry` |
| Untextured Mesh固有名のMaterial Pipeline | `phong_material_pipeline` |
| Untextured Mesh固有名のMaterial Config Loader | `phong_material_config_loader` |
| `.untextured_mat` | `.phong_mat` |

Material ValueはCPU側の反射係数を保持する。描画時に各Shaderがその係数をUniformとして利用できるため、値の意味は特定のMeshやShader Programに属さない。

**名称・概念の独立と、Registryインスタンスの共有は別の判断とする。** 本DecisionはPhong Materialの表現と名称を確定するものであり、`phong_material_registry`を複数Meshが共有することや、その長寿命OwnerをRenderer Frontendへ変更することまでは決定しない。

現行Untextured Meshの描画機能およびMaterialの反射係数の意味を変更せず、従来のMaterial ConfigのRequired / Optional / Default仕様を維持する。

### Context

従来、Phong反射係数を持つMaterialの型・Registry・Pipeline・Loaderには、Untextured Meshに対応した名称が付けられていた。

一方、今後実装するTextured Meshも同じPhong反射係数を使用することが想定される。反射特性を表すValueまで`untextured`と呼ぶと、Resourceの意味と描画方式による分類が混在する。

2026-10-09 DecisionでもPhong系反射特性をTextured Materialの基礎値として再利用する考え方は存在していたが、名称にはUntextured Mesh固有の意味が残っていた。

### Rationale

- Phong反射特性そのものと、Textureを使用するかどうかというMeshの描画方式を区別できる。
- Material Valueの意味を、現在の唯一のConsumerであるUntextured Meshに従属させずに表現できる。
- 将来のTextured Meshで同じMaterial Valueを利用しても、型名が矛盾しない。
- Registry実装の共通化、Registryインスタンスの共有、Registryの長寿命Owner変更を独立して判断できる。
- Material Valueの改名と、Renderer全体のResource Ownership再構成を同時に行わずに済む。

### Considered Alternatives

- **Untextured Mesh固有のMaterial名称を維持する。** 同じPhong反射特性を別Meshへ供給する際、Valueの名称が利用先と一致しなくなるため採用しない。
- **Materialの改名と同時に共有Registryへ移行する。** 名称とOwnershipは別の設計判断であり、現時点ではResource群が揃っていないため先行しない。
- **Phong系以外も含む万能な`material_t`を導入する。** 現時点で共通のContractが具体化しておらず、導入しない。

### Consequences

- Phong Materialの型・Config Loader・Registry・Pipeline・関連Assetには新名称を使用する。
- 現行Untextured Meshは`phong_material_t`と対応するRegistryを引き続き利用する。
- `untextured_mesh`から`solid_color_mesh`への将来的な改名は、Material Valueの命名整理とは別に扱う。
- `texture_map_t`および`textured_material_t`は現時点のSourceに存在するが、Textured Meshでの最終的な利用・廃止、Texture IDをMeshへ直接保持するかなどは、具体的な実装時に判断する。旧Decisionに記載された型構成を無条件の最終仕様としない。

### Revisit Conditions

- Phong以外のLighting / Material Modelが実装され、既存のMaterialの責務や名称が意味を表さなくなった場合。
- Textured Meshでの反射係数、Texture Map、Mesh Valueの実際の関係が確定した場合。

### Related Decisions / Documents

- 2026-10-09「Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する」
- 2026-10-13「Untextured Material ConfigurationはDiffuseのみを必須とし、その他の反射特性にデフォルト値を適用する」
- 2026-11-24「Renderer Resource Ownershipの再構成は描画Resource群の実装後に再評価する」
- `design_notes.md`

---

## Decision: Renderer Resource Ownershipの再構成は描画Resource群の実装後に再評価する

**Update (2026-12-09):** Textured MeshのDefault Texture導入を契機に、Registry / GPU Buffer ManagerのFrontend直接所有と対応Config再構成に関する保留を部分解除した。本書末尾の2026-12-09 Decisionsを優先する。Registryの存廃・型統合、GPU Buffer Instanceの新規共有、Resource Domain独立化は引き続き別の検討事項とする。

**Status:** Accepted（再構成の保留を決定。共有Registry構成そのものは未確定）  
**Update (2026-12-01):** VAOのShaderからの分離だけを独立した先行Refactoring（TODO-080）として実施し、その後EBO（TODO-002）、Text Refactoring（TODO-076）へ進む。Registry共有、Resource Domain再編、Config全面再構成の保留は維持する。2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」および2026-12-01「Static / Dynamic Renderingを同一Vertical Slice内の独立したResource管理経路として構成する」を参照。  
**Update (2026-11-26):** Resource DomainをSystemsから独立させる方向は決定した。実装はText Rendering完了後とする。ただしDirectory配置とRegistryインスタンスの共有・長寿命Ownerの再構成は別判断であり、後者の具体構造は引き続き未確定。2026-11-26「Resource DomainをSystemsから独立させる」を参照する。  
**Date:** 2026-11-24  
**Scope:** Renderer Frontend / Mesh Vertical Slice / Geometry / Phong Material / Texture / Registry Ownership / Deferred Architecture

### Decision

当面、既存RendererのMeshごとのVertical SliceとResource Ownershipを維持する。Phong Material RegistryおよびTexture RegistryをRenderer Frontend直下の共通Ownerへ移動する作業、Geometry Registryの名称ドメイン変更、Renderer Frontend Configの全面再構成を先行実施しない。

将来予定しているTextured Mesh、EBOを使用するIndexed Geometry、Text Rendering、UI Text Geometry等の利用形態が具体化してから、RegistryをMeshごとに所有するか、複数Meshで共有するかを再評価する。

**保留は、Registry共有の必要性を否定するものではない。** Phong MaterialとTextureについては、複数Shader / Mesh間の共有を要する合理的な用途が確認されている。一方、その用途を成立させるOwnership、Reference Right、Texture Binding、Geometry / GPU Bufferの責務の最終設計は未確定とする。

新しいMesh機能の開発は、現在のVertical Sliceを利用して進める。Registryの共有や抽象化は、実際に必要となった時点で、その機能とLifetime契約に基づき判断する。

### Context

Phong Materialの名称独立化をきっかけに、Resource Registryを描画Meshの名称ドメインから切り離し、Renderer Frontendが共有Registryを所有する案を検討した。

MaterialとTextureは次の点でGeometryと異なる。

- **Phong Material:** CPU上の反射係数であり、複数ShaderへUniformとして供給できる。Registryインスタンスの共有は自然な候補となる。
- **Texture:** GPU Texture Objectは特定のShader ProgramやVAOに固定されず、複数ShaderがTexture UnitとSampler Uniformを通じて参照できる。UIで選択したTextureを3Dモデルに適用する具体的な用途があり、Textureの共有Identityを扱う必要がある。
- **Geometry:** OpenGLのVBO自体はShader Programに直接従属せず、理論上は複数Shaderで利用できる。しかし現行GLCEでは、各Mesh SliceのShader / VAO、Vertex Layout、VBO Manager、Geometry RegistryのGPU Allocation管理が一組の描画契約を形成している。Geometry Registryだけを共通化すると、これらの関係を再設計する必要がある。

また、現行OpenGL 3.3 Texture BackendはTexture Resourceに`unit_number`を保持し、そのUnitへBindingする。Texture Objectの共有と、描画時にどのTexture UnitへBindするかの指定は本来別の責務として整理できるが、具体的なBackend API変更は未実施である。

したがって、現段階でMaterial / Textureの共有Registryだけを先行実装すると、Textured MeshやFont Atlasの追加時に再びOwnerやBinding Contractを変更する可能性があると判断した。

### Rationale

- 実装済みの描画Resourceだけから、将来のすべての共有関係を推測して固定しない。
- Geometry Registryが管理するCPU GeometryとVBO Allocationの関係を、根拠なく切り離さない。
- **Registryの実装共通化**と**Registryインスタンスの共有**を区別し、同じ型のRegistryを複数保持する構造も引き続き許容する。
- Mesh Render Resource間の依存を増やさず、新しい描画機能を独立して追加できる現在のVertical Sliceを活用する。
- 既存の描画動作を維持したまま、TextureやIndexed Geometryの実際のRequirementを観察できる。
- 現時点では価値の確定していないRenderer Frontend ConfigやResource Ownershipの大規模な変更を避ける。

### Considered Alternatives

- **Phong Material RegistryとTexture Registryを直ちにRenderer Frontendへ移動する。** 共有要件は存在するが、Texture BindingやTextured Meshの利用形態が未確定のため、実装順序として採用しない。
- **Geometry / Registry / PipelineをVertex型に由来する共通名称へ改名する。** Geometry RegistryはVertex型だけでなくTopology / Vertex Layout / VBO Allocationと結びつくため、現段階ではMesh Sliceと一致する名称ドメインを維持する。
- **OpenGLのGeometryは異なるShaderで共有できないとする。** 事実としてVBOはShader Programに直接従属しない。ただし、現在のGLCEのResource OwnershipとGPU Allocationの分担からは、Mesh別の管理が適している。
- **将来の共通化を禁止する。** UIと3Dモデルで同一Textureを使う等の具体的需要があり、共有可能性そのものは維持する。

### Consequences

- 現行のGeometry Registry、VBO Manager、Shader / VAO、MeshのVertical Sliceを維持する。これらの名前は当面、対応するMeshの名称ドメインに置く。
- `phong_material_registry`の名前はMesh固有でなくても、そのRegistryインスタンスを直ちにFrontend共通Ownerへ移すことは要求しない。
- 既存のTexture RegistryおよびTexture Unit Bindingの仕様を、このDecisionだけを理由に変更しない。
- Renderer Frontend Configの再構成は、Resource Ownershipの再評価と合わせて検討する。
- Textured Meshを追加する際にはEBO / Indexed Drawingを検討・整備する。ただしOpenGLのTextured DrawingそのものにEBOが必須という意味ではない。
- Text RenderingのFont AtlasとGlyph Geometryに関しても、実際のResource / Lifetime要件を確認してから最終構造を決める。
- 2026-10-09 Decisionにあった「異なるMesh間の共通Registryは作らない」という判断は、今後の共有可否を禁止するルールとして扱わない。また当時のTexture参照Lifetimeに関するReference Counting不採用の記述は、その後のRegistry Reference Right導入と区別し、現在の具体的なContractを各Registry / Frontend APIで確認する。

### Revisit Conditions

- Textured Meshと、そのGeometry・Material・TextureのResource Operationが成立した場合。
- Text RenderingとFont Atlas / UI Text Geometryの利用経路が成立した場合。
- 同一Textureまたは同一Phong Materialを複数Mesh / Shaderが参照する具体的な操作が実装段階に入った場合。
- Mesh Slice別のRegistryインスタンス維持が、Resource Identity、Reference Right、Lifetime、Frontend Config等に実害を生じさせる場合。

### Related Decisions / Documents

- 2026-10-09「Untextured / Textured MeshのMaterial構成とTexture参照lifetimeを分離する」
- 2026-10-25「Renderer FrontendをRenderer SubsystemのOwnership Rootとし、Modelの所有をApplication / Sceneへ分離する」
- 2026-10-27「Renderer FrontendをMesh Import / Release / Drawの公開境界とする」
- 2026-11-24「Phong MaterialをMesh固有の名称ドメインから分離する」
- `design_notes.md`
- `glce_near_term_todo.md`

---

## Decision: 固定幅Bitmap FontをOfflineでC Asset化し、静的Catalogから参照する

**Status:** Accepted（CPU側Asset / Catalog実装済み）  
**Update (2026-11-27):** CatalogはName / Cell Dimensionsから静的Assetを解決する役割を維持する。RegistryとPipelineは解決済みAsset Pointerを受け取るため、CatalogはRuntime Resource管理に直接依存せず、PipelineもCatalogを参照しない。2026-11-27「Font Asset Identityの解決とRuntime Resource管理を分離する」を参照する。  
**Update (2026-11-26):** Font Atlas AssetとCatalogのCPU側機能は実装済み。Atlas / CellのPixel寸法および`advance_x` / `line_height`は`int32_t`とし、列数・文字コード範囲は`uint32_t`を維持する。CatalogのCell Dimensionsも`int32_t`へ統一した。論理Atlas寸法からPacked Dimensionsを導出するAPIを追加した。Generatorの入出力契約は`tools/bdf_font_atlas_generator/README.md`に記載する。GPU Resource生成とRegistryも別Moduleとして実装済みだが、描画経路の統合は未完了。  
**Date:** 2026-11-25  
**Scope:** Font / Asset Compilation / Embedded / Runtime Dependency / Static Resource Identity  
**Updates:** 2026-11-24「Renderer Resource Ownershipの再構成は描画Resource群の実装後に再評価する」におけるText Renderingの未確定部分

### Decision

初期Text RenderingにはSpleenの固定幅Bitmap Fontを使用し、対象を印字可能ASCII `0x20`〜`0x7E`（95文字）、Spleenの6サイズ（5x8、6x12、8x16、12x24、16x32、32x64）に限定する。

FontのBDFはGLCE Runtimeで解析しない。Repository Root直下の`tools/bdf_font_atlas_generator/generate.py`を用い、開発時にBDFから**固定セルFont Atlas、Font Metadata、および1bit/pixelのPixel Data**を生成する。生成結果は`glce/engine/systems/renderer/resources/fonts/generated/`以下の`.h/.c`へC言語の静的データとして埋め込む。BMP AtlasやRuntime用Font Metadata Fileは必要としない。

- Glyphは文字コード昇順に16列の固定セルへ配置する。BDFの`FONTBOUNDINGBOX`、各Glyphの`BBX`と`DWIDTH`をConverterが解析・検証し、Glyph位置とBaselineを共通セルへ正規化する。
- Atlasは1bit/pixel、row-major、MSB-first、各行のByte Padding、左上原点とする。`row_stride = (atlas_width + 7) / 8`とする。
- 共通型`font_atlas_asset_t`はAtlas寸法、Cell寸法、列数、文字コード範囲、`advance_x`、`line_height`および`const uint8_t* pixels`を保持する。現時点でGlyph個別のUV / Advance配列は不要とする。
- 各生成`.c`はPixel DataとAsset Descriptorを`static const`で保持する。`.h`には`const font_atlas_asset_t* <font>_asset_get(void)`というGetter APIを生成し、実行期間全体で有効なBorrowed Pointerを返す。Initialize / Deinitialize / Freeは不要。
- Include Guardは生成先の`glce/`基準の実際の相対パスとファイル名から構成する。生成`.h/.c`にはDoxygenと自動生成元の記録を付け、`generate.py`はChatGPT生成と目的・使用方法を冒頭で明示する。
- Font Catalogは`font_catalog.h/.c`の静的な検索機能とし、`font_asset_catalog_find(font_name, width, height)`によりAssetを取得する。名前・サイズ・Getterの対応表は**手動管理**し、自動生成しない。実行時の登録 / 削除、Allocation、Reference Count、Catalog Instanceの生成は不要。
- Spleen由来のGlyph Dataに対応するBSD-2-ClauseのCopyright / License情報を、元Font Assetおよび生成物と結びつけて維持する。

この決定の「静的」とは**CPU側のFont Atlas Asset**に限る。Runtime生成されるGPU Font TextureのCreate / Destroy / Lifetimeとは区別する。

### Context

BDFをRuntimeで解析する方法、BDFからBMP Atlasと別Metadata Fileを生成する方法、`.h/.c`にはMetadataだけ埋め込みBMP LoaderでPixel Dataを読み込む方法を検討した。

初期要件では使用Font・文字集合・サイズが限定され、Fontは実行時に頻繁に変更されない。RuntimeのParser、ファイルI/O、長寿命CPU Pixel Allocationを設ける価値が小さい。一方、GPU Uploadや文字列描画は実行時操作として残る。

Font Catalogを自動生成する案では、ファイル名からFamily / Sizeを推測するか、BDF MetadataをGLCEの検索名へ変換する追加規則が必要になる。6種類の対応関係であれば、手動の表を1か所に置く方が単純と判断した。

`extern const font_atlas_asset_t`によるグローバルデータSymbol公開からGetter APIへ変更したのは、性能上の理由ではなく、生成`.c`をAssetの定義・所有の単位とし、外部にはBorrow操作のみを公開するためである。

### Rationale

- Font AssetのExternal Format / Glyph Rasterization / Baseline Normalizationを開発時のPython Toolへ閉じ込められる。
- RuntimeはBDF LoaderやBMP Loaderを経由せず、検証済みの固定表現を参照できる。
- 1bit/pixelの静的表現はROM / Flash容量を節約しやすく、Desktop / Embedded双方に利用できる。
- Font Catalogの動的Registry化を避け、Asset IdentityのAuthorityを名前・寸法と静的Getterの対応表へ集約する。
- MetadataとPixel DataのOwner / LifetimeをGenerated C Translation Unitへ閉じられる。
- 実行中のGPU ResourceのLifetimeを静的Font Assetと混同しない。

### Considered Alternatives

- **Runtime BDF Parser / Glyph Rasterizer。** 初期の固定Font集合に対して、Parser、Error Handling、Allocation、File I/Oの責務が増えるため採用しない。
- **BMP Atlas + Runtime Metadata Loader。** 生成するC Sourceだけで完結できるため採用しない。
- **CソースにはMetadataのみ生成し、Pixel DataはBMP Loaderへ委譲する。** RuntimeのAsset取得経路が2つになり、今回の用途では一貫性が弱いため採用しない。
- **1pixelを1byteまたはRGBAで静的保存する。** 固定幅Bitmap Fontの2値情報に対して静的容量を増やすため採用しない。
- **Generated Assetを`extern const`変数として公開する。** 技術的には成立するが、生成`.c`へ実体を閉じ込めるGetter方式を選択する。
- **CatalogのエントリをGeneratorで自動生成する。** 検索名 / サイズの解釈規則が増えるため、現在は手動の静的対応表を使用する。
- **CPU Font Assetに通常の参照カウント付きRegistryを設ける。** Static Lifetimeでは登録・解放・Right管理が不要なため採用しない。

### Consequences

- 現時点の`font_atlas_asset.h`と`font_catalog.h/.c`、生成済みSpleen Asset群をこの静的Asset Layerとして利用する。
- Font CatalogのAPI名と実際のファイル名は、`font_asset_catalog_find()` / `font_catalog.h/.c`である。
- GPU Font Texture、Text Geometry、UI Text Shaderについては後続Decisionを参照する。
- 生成済みAssetの契約と、BDF Converterが受理するBDFの条件・License条件を変更する場合は、Generatorと生成物を同時に更新する。

### Revisit Conditions

- Runtime Font Replacement / Hot Reload / User-provided Font / Multilingual Shaping等が正式要件になった場合。
- 固定幅・固定セルの表現では目的のFontを正しく格納できなくなった場合。
- Fontの種類・数が増え、Catalog手動対応表の保守が実際の負担になった場合。
- EmbeddedのROM / Flash配置や静的データのLinkingについて、対象Hardwareの制約が具体化した場合。

### Related Documents

- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`
- `glce/include/engine/systems/renderer/resources/fonts/font_atlas_asset.h`
- `glce/engine/systems/renderer/resources/fonts/font_catalog.h`
- `tools/bdf_font_atlas_generator/generate.py`

---

## Decision: UI Text Meshを独立Vertical Sliceとし、Font GPU Textureを専用管理する

**Status:** Accepted / Implemented（初回描画成功。包括的検証は後続Work）  
**Update (2026-12-01):** 通常UIとの独立性は維持し、Static / Dynamicを同じUI Text Sliceに置く。ProgramとFont Registryは共有し、VAO / VBOとCPU / GPUのAllocation経路は分離する。VAOはShaderでなくRender Resourceが所有するTargetとする。2026-12-01「Static / Dynamic Renderingを同一Vertical Slice内の独立したResource管理経路として構成する」および2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」を参照。現行実装は変更前のまま。  
**Update (2026-11-30):** 独立SliceをRenderer Frontendへ統合し、Shader / Font Registry / Linear VBO ManagerをText Render Resourceが所有する。旧Borrowed String Geometry案は後述の2026-11-30 Decisionで変更した。test_sceneで初回描画に成功した。以下の未実装記述は当時の履歴である。  
**Update (2026-11-29):** Dynamic VBOにはFrame単位のLinear Allocationを採用し、`linear_range_allocator`および`linear_vbo_manager`を追加した。Text Geometryは文字列をBorrowするOpaque Object、Text MeshはDraw Range / Font ID / Colorを保持するValue Typeとする方針を確定した。Text Geometry / Meshの実装と描画経路への統合、Reset Authority、GPU Synchronizationは未完了である。2026-11-29のGPU Buffer AllocationおよびText Geometry / Mesh Lifetime分離Decisionを参照する。  
**Update (2026-11-27 / F3):** `ui_text_mesh_shader`およびText専用VAOの基本実装が完了した。通常UIとのProgram / VAOの独立性に加え、Vertex型も独立させ、`ui_text_vertex_t`を採用した。ShaderはProgramとVAOを所有し、VBOおよびFont GPU Textureは所有しない。以下の旧UpdateにおけるText Shader未実装の記述は当時の履歴とする。2026-11-27「UI Text専用Vertex型を使用し、Texture座標を非正規化16bit整数で保持する」および「Font BitmapはGlyph Maskとして扱い、文字色をUniformで指定する」を参照する。Text Geometry、Dynamic VBO、Render Resource / Frontend統合、上位Ownerの具体化およびGPU Runtime Verificationは引き続き後続Workで扱う。  
**Update (2026-11-27):** `font_pipeline`の実装が完了した。RegistryはAsset Pointer Identityに基づいてGPU Resourceを共有する。独立Text Sliceの方針は維持するが、Text Shader / Geometry / Renderer Frontend統合と上位Ownerの具体的な構成は未実装である。下記の2026-11-26 UpdateにおけるPipeline未実装の記述は当時の履歴とする。2026-11-27「Font Asset Identityの解決とRuntime Resource管理を分離する」を参照する。  
**Update (2026-11-26):** 仮称`font_texture_cache`による独自管理案を、既存Resource Registryと同じReference Count方式の`font_registry`へ具体化した。静的CPU AssetはBorrow、GPU ResourceはRegistryが所有し、最後のReleaseで破棄する。通常Texture Registryとは独立した管理を維持する。以下のCache案・Entry管理未確定という記述は当時の履歴とし、2026-11-26「Font GPU Resourceの管理には既存Registry Architectureを適用する」を参照する。Text Sliceへの統合と`font_pipeline`は未実装。  
**Date:** 2026-11-25  
**Scope:** Renderer Frontend / UI Text Mesh / Shader / Render Resource / Font GPU Texture Ownership

### Decision

文字列の描画は通常の`ui_mesh`に混ぜず、**`ui_text_mesh`を独立したMesh Vertical Slice**として設計する。以下は独立したモジュール / Ownership Domainとする。

- `ui_text_mesh_t`（文字描画Request / Valueの表現。具体Fieldは未確定）
- `ui_text_mesh_shader`（専用Shader ProgramおよびText用VAOを担当する候補）
- `ui_text_mesh_render_resource`（Text SliceのGPU Resource / Lifetimeを統括）
- Font GPU Texture管理（仮称`font_texture_cache`。静的AssetとGPU Textureの対応を保持）
- String → Glyph配置 → Text VertexのGeometry生成経路

通常の`ui_mesh_shader`とはShader Programを共有しない。初期段階でVertex / Fragmentの一部に類似性があっても、Text専用Programを新設する。これにより、現行`ui_mesh_shader`のShader Program / VAO OwnershipをTextの都合で分解・共有化しない。

文字列から生成するGeometryは**Dynamic VBO**を使用する方針とする。Text用VAO / VBOは通常UI側とは独立したResourceとし、GLのShader、Texture、VAO、VBO、Draw等のlow-level operationは既存Renderer Backendの共通Mechanismを利用・必要に応じて拡張する。

静的なFont AssetはRegistryを持たない一方、GPU TextureはRenderer Backend Contextに従うLifetimeを持つ。**Font GPU Textureの長寿命OwnerはUI Text Mesh Render Resource Domain**とする。通常の`texture_registry`は経由せず、利用Font AssetとGPU Textureの対応を専用管理する。通常UIの`texture_id`をFontに流用することは要求しない。GPU TextureのGenerate / Deinitializeは必要であり、CPU Assetの不変性を理由に省略しない。

### Context

当初は既存`ui_mesh_shader`を再利用し、追加Dynamic VBOから同じShaderへDrawする案を検討した。しかし現行Shader ObjectはProgramとVAOを併せて管理しているため、異なるVBO構成の共有にはVAO管理を含む再設計が必要になる。

また、通常UI MeshはGeometry / Texture Registry IDから描画Resourceを取得するが、Text Geometryは文字列から生成・更新され、Font Atlasは通常Textureとは異なる静的CPU AssetとGPU Residencyの関係を持つ。Font用GPU TextureをRegistry抜きで作るだけでは、Texture IDのIdentity / Storage / Release経路が欠落するという問題が生じた。

### Rationale

- 通常UI / UI TextのGeometry更新方式、Texture Identity、Lifetimeを独立に扱える。
- Shaderの共有のためだけに既存UI SliceのVAO / Program Ownershipを再編せずに済む。
- Text専用ShaderでPacked BitmapのBit Extraction等を自由に実装できる。
- Font GPU TextureのOwnerを明示し、静的CPU Font AssetとGPU Resourceを別のLifetimeとして扱える。
- 短期の重複よりVertical Sliceの責務と拡張可能性を優先できる。

### Considered Alternatives

- **通常`ui_mesh`へText Geometryを追加する。** Registry IDを中心とする通常UIと、動的Text Geometryの更新モデルが異なるため採用しない。
- **通常`ui_mesh_shader`のProgramをTextと共有する。** 現行Shader / VAO Ownershipの変更が必要となり、Text固有のサンプリングにも制約があるため採用しない。
- **通常`texture_registry`へFont Textureを登録する。** CPU Texture Resource保持や参照権管理を含む従来契約をFont専用Textureへ適用する必要がないため、現段階では採用しない。
- **GPU Textureを毎回Create / Destroyする。** Text描画のたびにGPU Uploadするのではなく、Text SliceのLifetime中でGPU Textureを保持して再利用する方針を選択する。
- **Font GPU Textureに通常UIの`texture_id`を付与する。** ID解決のためにTexture Registryとの接続が必要になるため、Font専用対応管理を採用する。

### Consequences

- Renderer Frontendに`ui_text_mesh_render_resource`を統合する作業を追加する。
- 通常`ui_mesh`は従来構造を維持する。Text側のShader / Render Resource / Draw APIは新設する。
- GPU TextureをFont Assetから作る際のBackend Texture Format、Sampling、Upload仕様は次Decisionに従う。
- GPU Font Textureの生成タイミング（eager / lazy）、Entry管理の方法・上限、Backend Handleの公開範囲、Draw時の選択方法、Failure Rollback、Dynamic VBOの更新方式、Mesh Valueの文字列Lifetimeは実装前に決める。**専用管理を採用したことは、具体的なCache実装やAPIまで確定したことを意味しない。**

### Revisit Conditions

- Text / UIのShaderやResource管理で実際に維持コストの高い重複が確認された場合。
- 複数Vertical Sliceで同一GPU Font Atlasを共有する具体的要求が生じた場合。
- Dynamic VBOの性能・同期・容量制約が、別のBuffer Strategyを必要とする場合。

### Related Documents

- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`
- 2026-11-24「Renderer Resource Ownershipの再構成は描画Resource群の実装後に再評価する」

---

## Decision: Font GPU AtlasをRGBAへ展開せずPacked Bitmapのまま整数Textureで扱う

**Status:** Accepted / Implemented（Packed Bitmapによる初回描画成功。全Glyph等の検証は未完了）  
**Update (2026-11-30):** GL_R8UIへのPacked UploadとBit Extractionを用いた基本文字描画に成功した。Sampling境界・全サイズ・通常Texture回帰等の検証は残る。旧Updateの統合未完了は当時の履歴である。  
**Update (2026-11-27 / F3):** Text専用Fragment ShaderによるPacked Byteの取得とMSB-firstのBit Extractionを実装した。Texture座標は左上原点の非正規化Logical Atlas Pixel座標とし、Shader内の正規化・逆変換・Y反転を行わない。文字色はRGBA Uniformで指定し、Mask=0ではAlpha=0、Mask=1ではUniform Alphaを出力する。以下のMask=1を不透明とする記述は当初の想定であり、現行仕様は2026-11-27のText Vertex / 座標表現およびGlyph Mask / Text Colorの2件のDecisionに従う。旧UpdateのShader未実装という記述、本文の文字色・座標方向未確定という記述も当時の履歴である。Packed Upload方式と整数Textureの採用は維持する。Glyph Cell / Atlas境界、Sampler / Texture Unit、Blend / Depth StateおよびGPU Runtime Verificationは未完了である。  
**Update (2026-11-27):** `font_gpu_resource_destroy()`を追加し、Font GPU Resourceの生成・破棄のAPIを同じModuleへ集約した。既存`texture_gpu_resource_t`の再利用とPacked Upload方式は維持する。RegistryとPipelineの実装も完了したが、ShaderとGPU Runtime Verificationは未完了である。  
**Update (2026-11-26):** `font_gpu_resource`は既存`texture_gpu_resource_t`を再利用し、Packed Dimensions、R8UI、Nearest Filter、Clamp to Edgeを指定して静的Pixel Dataを直接Uploadする。GPU FormatはCreate時に確定する。GL33 Backend初期化時に`GL_UNPACK_ALIGNMENT = 1`を設定する方針へ整理した。2026-11-26のTexture表現分離およびTexture UploadのDecisionを参照する。GPU実機でのUpload・描画の確認は統合時に行う。  
**Date:** 2026-11-25  
**Scope:** Text Rendering / Font Texture / GPU Memory / Shader Sampling / OpenGL 3.3

### Decision

BDF Converterが出力した1bit/pixelのAtlasを、GPU Upload時にもRGBA8 / R8へ展開しない。OpenGL 3.3 Backendでは**`GL_R8UI`の整数TextureにPacked Byte列をそのまま格納**し、`ui_text_mesh_shader`がFragment Shaderで必要なBitを抽出する方式を採用する。

`GL_R8UI`はNativeな1bit Textureではない。1 Texel（8bit）へ8論理Pixelを格納することで、**実効1bit/pixel相当の密度**を実現する。

- Textureの物理寸法は`((atlas_width + 7) / 8, atlas_height)`とする。論理Atlas寸法は`font_atlas_asset_t`に保持する。
- CPU AssetのRow-major / MSB-first / Byte Paddingの契約を保持して転送する。
- GL33では`GL_R8UI`、`GL_RED_INTEGER`、`GL_UNSIGNED_BYTE`で整数TextureをUploadする方向とする。
- Shaderは`usampler2D`と整数演算で`x / 8`に対応するByteを`texelFetch`し、`bit_index = 7 - (x % 8)`から0/1のMaskを得る。
- 初期のSamplingはNearest相当とし、整数TextureのLinear Filteringや補間によるSmooth Renderingは要求しない。
- Mask=0を透明、Mask=1を不透明として、Fragment OutputのAlphaを作る。Alpha BlendingのBackend描画State管理は別途実装する。
- Texture生成・Upload等のGL API呼出しはRenderer Backendの責務とし、Font Resourceの外部APIにOpenGL固有のenumを漏らさない。

文字色、拡大縮小、行間、UVとGPU Texture Rowの上下方向の変換、Sampler / Texture Unitの具体契約は、Text Slice実装時に定義する。

### Context

当初、既存UI Shaderを再利用するため、CPU Assetを1bit、Upload時に一時RGBA8へ展開してGPU上はRGBA Textureにする方針を採用した。途中ではGPU上をR8にする案や、R8 TextureのSwizzleを利用する案も検討した。

しかし、その後に`ui_text_mesh`、`ui_text_mesh_shader`、`ui_text_mesh_render_resource`を独立させる設計へ変更した。通常UI ShaderのRGBA Sampling互換性を維持する必要がなくなったため、Packed BitmapをそのままGPUへUploadする方針を改めて採用した。

例えば32x64セル、16列×6行のAtlasでは、論理512×384 Pixel（Packed Textureは64×384 Texel）に対し、Packed Dataは24KiB、RGBA8では768KiBとなる（Texture内部の実物理Allocation量はBackend / Driver依存）。Packed方式ならGPU容量だけでなくUpload時のRGBA一時RAMも不要になる。

### Rationale

- Static CPU Asset、Upload Buffer、GPU Storageの全段階でPacked Bitmapを維持できる。
- Embeddedで問題になり得る一時RGBA BufferのPeak RAMを回避できる。
- Shader ProgramがText専用になったため、GPU Bit Extractionの追加が通常UIへ波及しない。
- Spleenの2値Bitmap特性とNearest Samplingが一致する。
- OpenGL固有の整数Texture機能をBackendとText専用Shaderの実装境界に限定できる。

### Considered Alternatives

- **1bit Static Asset → Temporary RGBA8 → GPU RGBA8。** 既存UI Shader共有時には合理的だったが、専用Shaderを採用したため現在は採用しない。
- **1bit Static Asset → Temporary R8 → GPU R8。** RGBAより少ないGPU Memoryだが、一時展開と1byte/pixelのGPU Storageを要するため採用しない。
- **GPU向けのNative 1bit Texture Format。** OpenGL 3.3の通常Texture Uploadでは要求どおりの汎用1bit形式を直接使用できないため、R8UIをByte Packed Storageとして利用する。

### Consequences

- GPU Upload時のRGBA展開Module / Temporary Bufferは当面作らない。
- GL33 BackendにPacked Font Atlasを格納するTexture操作、整数TextureのFilter設定、必要なBackend Handle / Lifetime APIを追加・確認する。
- UI Text Fragment Shaderは通常UI Shaderとは独立し、整数Texture Sampling / Bit復元を行う。
- GlyphごとのUVは論理Atlas座標で表現し、Shaderで論理Pixel → Packed Byte Texelへ変換する。Atlasの左上原点とGPU座標系の整合を実装時にテストする。
- Alpha Blendingは描画結果の合成に必要であり、Text Shaderだけでは完結しない。

### Revisit Conditions

- 対象Graphics Backendに整数Textureがなく、Packed方式を同等に実現できない場合。
- Text RenderingのProfileでBit ExtractionのCostが許容できない場合。
- Filtered / Antialiased / Smooth Scaling等、2値Bitmap以外の描画品質が要件になった場合。
- 文字色、複数Texture Unit等のRuntime描画要件に応じ、Sampler Contractを拡張する場合。

### Related Documents

- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`

---

## Decision: TextureのCPU側Pixel RepresentationとGPU側Storage Formatを分離する

**Status:** Accepted / Implemented（Resource表現・Backend Texture操作の再編。GPU実機検証は別途実施）  
**Date:** 2026-11-26  
**Scope:** Texture / CPU Pixel Layout / GPU Storage Format / Semantic Ownership / Renderer Backend Boundary

### Decision

CPU側のPixel Dataの表現と、GPU側のTexture Storage / Samplingに関する設定を異なるSemanticとして扱う。CPU / GPU双方で共通のMetadata型を要求せず、従来の`texture_resource_info_t`を廃止する。

CPU側では`texture_cpu_pixel_layout_t`が`width`、`height`、`channel_count`を保持する。現在の通常Texture CPU Resourceでは、各Channelを8bitとし、Pixel DataはChannelをInterleaveしたTightly PackedなByte列として扱う。Width / Heightは`int32_t`、Channel Countは`uint8_t`とする。現在のCPU Layoutが許容するChannel Countは1 / 3 / 4であり、BMP Loaderの対応範囲は3 / 4である。Pixel Data SizeはLayoutからchecked multiplicationによって導出し、独立したMetadata Fieldとして重複保持しない。

GPU側では`texture_gpu_config_t`がGPU Storage Format、Min / Mag Filter、S / T方向のWrap設定を保持する。Texture Unit IndexはConfigに含めず、Resource生成時に別途指定する。GPU FormatはCreate時に確定し、以降のUploadでは改めて指定しない。現在のFormatは`TEXTURE_FORMAT_RGB8`、`TEXTURE_FORMAT_RGBA8`、`TEXTURE_FORMAT_R8UI`とする。R8UIでは現行のMin / Mag Filterの選択範囲において両方をNearestとする契約をGPU Config Validatorで定義する。

CPU側とGPU側の対応付けは、CPU Resourceの表現そのものではなく、それをGPU Resourceへ接続するOperationの責務とする。

```text
BMP Loader / Solid Color Generator          Static Font Atlas Asset
                ↓                                       ↓
texture_cpu_resource                         font_gpu_resource
                ↓                             R8UI / Packed Dimensions
texture_pipeline                                       │
RGB8 / RGBA8の選択                                     │
                └─────────────┬─────────────────────────┘
                              ↓
                     texture_gpu_resource
                              ↓
                       Renderer Backend
```

通常TextureのPipelineはCPU Layoutを基にGPU Formatを決定する。Font Atlasは通常TextureのCPU Pixel Layoutへ変換せず、`font_gpu_resource`が論理Atlas寸法から導出したPacked Dimensionsと静的Pixel Dataを直接GPU Resource生成へ渡す。いずれの経路も既存の`texture_gpu_resource_t`を使用する。

### Context

Text Renderingの導入により、RGB / RGBAの通常Textureとは異なるR8UI整数Textureを扱う必要が生じた。Font Atlasは1bit/pixelのBitmapをByte単位にPackした静的Assetであるため、CPU上の論理Pixelの寸法とGPU上のTexelの寸法は一致しない。

従来のようにCPU / GPUでTexture Metadataを共通化すると、CPU側のChannel CountにGPU Storage FormatやSamplingの意味まで持たせることになり、同じ1 Channelでも正規化値と符号なし整数値の違いを表現しにくい。また、通常Texture CPU ResourceをFontにも要求すると、静的Pixel Dataのために不要なCPU Resource ObjectやOwnership管理を導入することになる。

当初はGPU FormatごとにUpload APIを分ける方法も検討した。しかしTexture Create時にFilter設定を行う以上、FormatがUpload時まで確定しない構造では、整数TextureとFilterの組み合わせをCreate時に判断できない。そのためFormatをGPU Configへ含めてCreate時に確定し、Upload処理は保持済みFormatに従う単一APIとした。

### Semantic OwnershipとModule配置

| 対象 | Semantic / Resource Owner |
|---|---|
| CPU Pixel Layout、Data Sizeの導出とLayout Validity | `resources/textures/core/texture_cpu_resource_types.h/.c` |
| GPU Format、Filter、Wrapおよび組み合わせのValidity | `renderer_backend/core/renderer_backend_texture_types.h/.c` |
| CPU Pixel StorageのOwnership | `texture_cpu_resource` |
| Backend Texture HandleのOwnership | `texture_gpu_resource` |
| CPU表現からGPU表現への対応付け | `texture_pipeline`、`font_gpu_resource`等の具体的な生成経路 |
| Font Atlasの論理表現とPacked Dimensions | `font_atlas_asset` |

型を同じTexture関連という理由だけで集約せず、各Semanticを定義・利用する責務に従って配置する。GPU Texture設定はBackend側の契約として扱い、OpenGL固有のEnumへの変換はConcrete Backend内部に閉じる。

`renderer_types.h`の残りの型についても整理を検討したが、ファイルの廃止自体を目的としない。Applicationが使用するRenderer-levelの型をBackend Coreへ移し、ApplicationからBackendへの新たな依存を発生させる構成は採用しない。現行の共通Renderer型の配置とHeader公開範囲については、Renderer全体の責務整理と合わせて再評価する。

### Rationale

- CPU側のPixel表現を特定GPU Storage Formatへ固定せずに済む。
- GPU FormatとSampling設定の整合性をCreate時に確認できる。
- CPU ResourceとGPU Resourceで同じMetadataを重複保持する必要がなくなる。
- 静的Asset等、通常Texture CPU Resourceを必要としない生成経路でもGPU Resourceを再利用できる。
- CPU側のChannel CountとGPU上のTexel Formatの意味を区別できる。
- 新しいCPU表現が必要になった場合、具体的なImport / Resource生成経路で対応できる。

### Considered Alternatives

- **CPU / GPU共通のTexture Metadataを維持する。** CPU StorageとGPU StorageのSemanticが異なり、FontのPacked表現を自然に扱えないため採用しない。
- **Upload時にGPU Formatを指定する、またはFormat別のUpload APIを設ける。** FormatとCreate時のFilter設定との関係を別Operationに分散させるため採用しない。
- **CPU側にもGPU Formatと同等の汎用Pixel Format体系を導入する。** 現行の通常CPU Pixel Layoutで必要な機能を表現でき、Fontには独立した静的表現があるため先行導入しない。
- **すべてのGPU Textureを通常Texture CPU Resourceから生成する。** 静的Font Asset等に不要なCPU Resource生成・Storage管理を要求するため採用しない。

### Consequences

- BMP LoaderはExternal Trust Boundaryとしての責務を維持し、GPU Formatの選択を行わない。
- 通常Texture RegistryのCPU / GPU Resource Ownership Commitは維持する。CPU側のMetadata変更はこのOwnershipを変更するものではない。
- GPU ResourceはUpload後のCPU Pixel Storageを所有しない。Font生成時も静的Pixel Dataを一時Borrowする。
- GPU Format固有のConfig検証はBackend Texture Typesへ集約する。実DeviceのCapability / Size LimitやGPU Error Handlingの具体方針は独立Workで設計する。

### Revisit Conditions

- 現行の8bit Interleaved CPU Layoutでは表現できないImage / Pixel Sourceを通常Textureとして共有する具体的需要が生じた場合。
- Mipmap、HDR、Depth Texture、圧縮Texture等によってGPU FormatとConfigの関係を拡張する必要が生じた場合。
- CPUとGPUのResource Domainを再配置し、現在のPipeline / Backend境界を再設計する場合。

### Related Decisions / Documents

- 2026-08-30「Texture RegistryをCPU / GPU Texture Resourceのownership commit boundaryとする」
- 2026-10-02「Texture resource validation responsibilityをBMP Loader / Resource Core / Texture CPU Resourceへ分離する」
- 2026-10-15「Texture Resource MetadataのSemantic OwnerをTexture Domainとし、Loaderからの直接利用を当面維持する」
- 2026-11-25「Font GPU AtlasをRGBAへ展開せずPacked Bitmapのまま整数Textureで扱う」
- `font_text_rendering_spec.md`

---

## Decision: GL33 BackendのTexture UploadはTightly Packed Pixel Dataを前提とする

**Status:** Accepted / Implemented（Backend初期化とUpload経路。実GPUでの確認は別途実施）  
**Date:** 2026-11-26  
**Scope:** Renderer Backend / OpenGL 3.3 / Texture Upload / Pixel Store / State Ownership

### Decision

GL33 BackendのTexture Uploadへ渡すPixel Dataは、指定されたGPU Formatと物理Texture寸法に対応するTightly PackedなByte列とする。Row Alignmentのためだけの追加Paddingは要求しない。Packed Font Atlasの最終Byte内の未使用BitはFont Asset表現の一部であり、OpenGLのRow Alignment用Paddingとは区別する。

`gl33_backend_initialize()`で`glPixelStorei(GL_UNPACK_ALIGNMENT, 1)`を実行する。各Texture UploadはこのBackend初期化済みStateを前提とし、個々のUploadでUnpack Alignmentを変更・復元しない。GLCEが管理するContextでこのStateを維持することを前提とする。

Backendは低レベルなTexture操作を提供する。Upload APIは対象TextureがCallerによって事前にBindされていることを要求し、内部でBind / Unbindを行わない。Create、Bind、Upload、UnbindというResource生成手順とFailure時の処理は`texture_gpu_resource`が構成する。

### Context

Packed Font Atlasの導入時、`mock_glPixelStorei()`をUpload経路に追加せずに済むよう、1行あたりのByte数を4の倍数に制限する案を検討した。

しかし、例えばSpleen 5x8の95文字を16列×6行へ配置したAtlasは、論理寸法80×48 Pixel、Packed寸法10×48 Texel（480 Byte）となる。R8UIでは1 Texelが1 Byteであるため1行は10 Byteであり、4の倍数ではない。4 Byte Alignmentを要求すれば、Atlasの配置規則を制限するか、表現上不要なRow Paddingを追加する必要がある。通常RGB8 Textureでも、Widthによっては同じ問題が生じる。

GLCEがBackend初期化とTexture Uploadを管理する現在の構造では、Unpack Alignmentを初期化時に一度だけ1へ設定することで、余分なData加工やUploadごとのState変更を避けられると判断した。

また、Upload APIの内部で自動的にTextureをBindする案も検討した。しかしBackendは個々の低レベルOperationのMechanismを提供し、複数Operationを組み合わせたResource Lifecycleは上位Resource Moduleが構成する方針であるため、Bindを暗黙に実行する構造は採用しなかった。

### Rationale

- Packed Font AtlasをそのままUploadでき、Alignmentのための再Packingを必要としない。
- 通常RGB / RGBA Textureも同じTightly Packed契約で扱える。
- TextureごとのPixel Store Stateの変更・復元を行わずに済む。
- Backend操作のState前提と、GPU Resource生成のOrchestrationを区別できる。

### Considered Alternatives

- **Row Byte Countを4の倍数に限定する。** Font Atlasや通常RGB Textureの有効な寸法を不必要に制限するため採用しない。
- **Uploadごとに`GL_UNPACK_ALIGNMENT`を変更し、元に戻す。** GLCE管理下のContextでは固定した契約を利用できるため現段階では採用しない。
- **Upload API内部でBind / Unbindを行う。** Backendの個別OperationにResource生成手順の一部を暗黙に含めるため採用しない。

### Consequences

- Upload Callerは対象TextureのBindと、Format / 寸法に対応する十分なPixel Storageを保証する。
- Font AtlasのPacked WidthはRow Byte Countと一致し、Alignment用の追加Storageを必要としない。
- Backend初期化後のUnpack Alignmentを他のOperationで変更する機能を導入する場合は、本契約との整合を考慮する。
- このDecisionはGPU APIの成功検出やHardware Capability検査の方針を確定するものではない。それらは独立したGPU Error Handling Workで検討する。

### Revisit Conditions

- 外部Library等が同じGL ContextのPixel Store Stateを変更する要件が生じた場合。
- Row Strideを持つ外部BufferをCopyなしでUploadする必要が生じた場合。
- 複数Contextの初期化・共有や別Graphics BackendによってUpload契約の見直しが必要となった場合。

### Related Decisions / Documents

- 2026-11-25「Font GPU AtlasをRGBAへ展開せずPacked Bitmapのまま整数Textureで扱う」
- 2026-11-26「TextureのCPU側Pixel RepresentationとGPU側Storage Formatを分離する」
- `font_text_rendering_spec.md`

---

## Decision: Font GPU Resourceの管理には既存Registry Architectureを適用する

**Status:** Partially Superseded（Registry管理方式は維持。Identity / Name Ownership / Pipelineの設計は2026-11-27 Decisionで更新）  
**Update (2026-11-29):** GPU ResourceのAllocation方式を上位Registryへ漏らさない方針を、今回のLinear VBO Managerでも採用した。独立したObjectのAllocation方式を知るModule自身のValidatorで必要なAllocation Validityを検査し、上位ModuleはChild Validatorへ委譲する方向とする。Automatic Validationを全APIへ一律追加しない。既存Validatorの横断修正は後続Workとし、一般規則は`validation_policy.md`で扱う。以下のChoco Stringに関する記述は当時の実装状態を記録したものである。  
**Update (2026-11-27):** Reference Count方式、固定Capacity、CPU AssetのBorrowとGPU ResourceのOwnは維持する。一方、Name + Cell DimensionsによるRegistry検索をAsset Pointer Identityへ変更し、Resource NameとChoco Stringへの依存を除去した。RegistryはAssetのFieldを参照しない。`font_pipeline`および`font_gpu_resource_destroy()`も実装済み。以下のName所有・寸法比較・Choco String検査・Pipeline未実装に関する本文は当時の履歴であり、現行IdentityとLifecycleの正本は2026-11-27「Font Asset Identityの解決とRuntime Resource管理を分離する」とする。  
**Date:** 2026-11-26  
**Scope:** Font Catalog / Font Registry / GPU Resource Ownership / Reference Rights / Validation Boundary

### Decision

Font GPU Resourceの管理には独自のCache Architectureを導入せず、既存のResource Registryと同様のReference Count方式を採用する。通常の`texture_registry`とは別に`font_registry`を設けるが、GPU Resourceの型は既存の`texture_gpu_resource_t`を再利用する。

Font CatalogとFont Registryは異なる責務を持つ。`font_catalog`は実行期間全体で有効なStatic Assetを検索する。一方`font_registry`はRuntimeに登録されたFont GPU Resourceと、その利用権・Lifetimeを管理する。

Registryの検索KeyはFont Name、Cell Width、Cell Heightの組み合わせとする。Cell DimensionsはFont Atlas AssetのFieldから取得し、Registry Entryに重複保持しない。Atlas全体のLogical DimensionsやPacked DimensionsをFont Sizeの識別に使用しない。

```text
Font Catalog
    static Font Name / Cell Dimensions / Asset Getterの対応

Font Registry Entry
    owns     resource_name
    borrows  const font_atlas_asset_t* atlas_asset
    owns     texture_gpu_resource_t* gpu_resource
    manages  reference_count
```

Registryは生成済みGPU Resourceを受け取り、Register成功時にOwnershipを移転する。最初の利用権をRegisterで成立させ、登録済みResourceの再利用にはAcquireを使用する。Releaseで利用権を返却し、最後の利用権が失われた時点でGPU ResourceとRegistry所有のNameを破棄してEntryをEmpty Stateへ戻す。CPU Asset自体は破棄しない。

Registry本体・Entry配列は既存Registryと同じSubsystem Allocatorによる固定Capacityの構造を使用する。GPU Resourceの生成とCatalog検索はRegistryの責務に含めない。後続のStatelessな`font_pipeline`でCatalog、GPU Resource生成、Registryを接続する方針とするが、具体的なPipeline APIや上位Ownerへの統合は未実装である。

### Context

2026-11-25のText Slice独立化のDecisionでは、Font GPU Textureを通常Texture Registryから分離し、仮称`font_texture_cache`によって管理することを想定していた。静的CPU AssetにはRuntimeの参照カウントやAllocation管理が不要であるが、GPU TextureはRuntimeに生成・破棄されるため、複数のTextから共有する場合にはLifetime管理が必要となる。

実装を具体化すると、必要な機能はIdentityによる検索、登録、利用権取得、利用権解放、ResourceのBorrowであり、既存Registryが担当する責務と一致した。CPU側をOwnせずBorrowする点は異なるものの、それだけのために別のCache管理方式を導入する必要はないと判断した。

Registry EntryへCell Width / Heightを独立Fieldとして保持する案も検討した。しかしStatic Assetに同じ情報が存在し、不変のFieldを参照できるため、重複保持を行わない構造とした。

### Validation Boundary — Registryの契約とFontの契約を分離する

Font RegistryのCanonical InvariantはRegistry自身の管理責務を対象とする。Empty / Registered State、Reference Count、Name、Borrowed Asset Pointer、Owned GPU Resource等の管理関係を検査する。

Cell DimensionsはRegistryでは検索Keyとして比較するだけであり、配列Index、Allocation Size、Glyph配置等の計算には使用しない。このためCell Width / Heightの正値条件をRegistry固有のPreconditionやCanonical Invariantには含めない。

- `exists`は一致するEntryが存在しない場合、通常の検索結果として`SUCCESS`と`false`を返す。
- `acquire`は一致するEntryが存在しない場合、Registry Stateを変更せず`BAD_OPERATION`を返す。
- `register`でもCell Dimensionsの値域だけを理由に拒否しない。例えば負数のCell Widthを持つAssetが渡されたとしても、Registryの検索・登録・Reference Count管理・Releaseは成立する。

これは負数やゼロのCell DimensionsをFontとして有効と定義するものではない。Fontとしての寸法のValidityは、Glyph配置、Vertex生成等で実際にそのSemanticをConsumeするModuleが、Operationに必要な契約に従って扱う。Static Assetの生成契約も維持する。

RegistryがBorrowするAssetは登録期間中に有効で、検索Keyに用いるFieldを含め不変であることをCallerの契約とする。また、登録するGPU Resourceが当該Font Atlas Assetから生成されたものであるという対応関係もCaller側で成立させる。RegistryはPixel Dataの内容やGPU Storageの由来を再認証しない。後続Pipelineでは正しいAssetからGPU Resourceを生成して登録する経路を構成する。

### Validation Boundary — GPU ResourceのAllocation方式を隠蔽する

`texture_gpu_resource_t`はOpaque Resourceである。Font Registryが必要とするのはGPU ResourceのValidityとOwnership Transfer / Destroy契約であり、そのObjectをGeneral Allocatorから確保したという実装詳細ではない。

そのため、Font RegistryのEntry ValidatorからGPU Resourceに対する`general_allocator_ptr_is_allocated()`を除去し、`texture_gpu_resource_is_valid()`へ委譲する。GPU ResourceのAllocation方式を変更した場合に、その変更がRegistryへ波及する構造を避けるためである。

この判断はAllocation Validityの診断自体を不要とするものではない。Resource自身が保証すべき診断と、Registryが必要とする契約を分離する。現時点のGPU Resource Validatorが提供する検査範囲を超えるAllocation Livenessの保証が、委譲によって自動的に得られるわけではない。

Choco StringについてはContainer Layerとの現行の関係を踏まえ、Registry側の`general_allocator_ptr_is_allocated()`を当面維持した。すべてのOpaque Typeに対するAllocation検査を一律に廃止するProject-wide Policyを決定したわけではない。共通のValidation実行規則は`validation_policy.md`に従う。

### Rationale

- Font専用の新しいLifetime管理方式を追加せず、既存Registryの操作・Ownership契約を利用できる。
- 静的AssetのLifetimeとRuntime GPU ResourceのLifetimeを独立して扱える。
- 同一Fontを複数Consumerが使用する間、同じGPU Resourceを共有できる。
- EntryにCell Dimensionsを重複保持しないため、対応するField間Invariantを追加せずに済む。
- Registry固有の管理契約と、Fontとしての描画契約を区別できる。
- Opaque GPU Resourceの内部Allocation方式をRegistryへ漏らさずに済む。

### Considered Alternatives

- **独自Font Texture Cacheを実装する。** 現時点で必要なResource管理機能は既存RegistryのPatternで表現できるため採用しない。
- **通常Texture Registryをそのまま利用する。** CPU Texture ResourceをOwnする通常Textureの契約と、静的Font AssetをBorrowする契約が異なるため採用しない。
- **静的Font Atlas自体をReference Count管理する。** CPU AssetはStatic Lifetimeであり不要なため採用しない。
- **Cell DimensionsをEntryへCopyする。** 不変Assetの同じFieldを重複保持する必要がないため採用しない。
- **Fontとしての寸法の妥当性をRegistryでも検査する。** 検索Keyの比較とResource管理には正値条件を必要とせず、ConsumeするOperationの契約と分離する方針とした。
- **RegistryからGPU ResourceのAllocation方式を直接検査する。** Opaque Resourceの実装詳細に依存するため採用しない。

### Consequences

- Font Registryは既存RegistryのResult Domainを使用し、NameとGPU Resourceの所有、AssetのBorrow、Reference Rightの管理を担当する。
- Font Catalogは静的検索機能のまま維持する。Catalogに存在することとGPU Resourceが登録されていることは別の状態となる。
- Font GPU Resourceの長寿命OwnershipはRegistryに置く。Text Sliceへの統合時にはRegistryのDeinitializeをBackend ContextのLifetime内で完了させる。
- RegistryにはGPU Resource生成やCatalog検索を持ち込まず、Pipelineへ接続責務を置く。
- Font Registryは実装済みだが、Pipeline、Text Shader、Text Sliceの統合、およびGPUを用いたRuntime Verificationは後続Workで扱う。

### Revisit Conditions

- Runtime Font Replacement等によってCPU AssetのStatic Lifetime / Immutability契約が成立しなくなった場合。
- GPU ResourceをReference Countが0になっても保持するResidency / Eviction Policyが具体的に必要になった場合。
- 複数Text Sliceや別System間での共有が、現在のRegistry Ownershipでは成立しない場合。
- GPU ResourceのAllocation診断を含む共通Validation Architectureを再構成する場合。

### Related Decisions / Documents

- 2026-09-12「Resource Pipelineはstateless orchestrationとして維持する」
- 2026-11-25「固定幅Bitmap FontをOfflineでC Asset化し、静的Catalogから参照する」
- 2026-11-25「UI Text Meshを独立Vertical Sliceとし、Font GPU Textureを専用管理する」
- `validation_policy.md`
- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`

---

## Decision: Resource DomainをSystemsから独立させる

**Status:** Accepted / Implementation Deferred（方向性のみ確定。具体的な配置・Ownership再編は未確定）  
**Date:** 2026-11-26  
**Scope:** Engine Architecture / Resource Domain / Renderer Boundary / Directory Structure / Deferred Refactoring

### Decision

現在`engine/systems/renderer/resources/`配下に集約しているResource Domainについて、将来はSystemsから独立したResource Domainへ再構成する方向を採用する。想定する独立領域は`engine/resources/`とする。

ただし、現行`resources/`以下の全Moduleを機械的に移動することを決定したものではない。CPU Resource、Asset Loader、GPU Resource、Shader、Registry、Pipeline、Buffer Manager等について、実際のSemantic OwnershipとDependencyに従い具体的な配置を検討する。Renderer Backendおよび描画実行に固有の責務はRenderer側に閉じることを基本とする。

Text Renderingの実装中にこの再編を始めると作業Scopeが大きく拡張するため、現在の配置を維持してText Renderingを完成させた後に着手する。

### Context

2026-10-15には、CPU Resource、GPU Resource、Registry、Pipeline等の配置が複数の領域に分散していたため、Renderer用途のResourceをRenderer Domainへ統合した。この統合は当時のResource LifecycleやDependencyを理解しやすくするために有効であり、実装も完了している。

その後、Mesh Slice、Material、TextureおよびResource管理機能の実装が進み、Renderer自体の描画実行責務と、Rendererが利用するResourceの表現・生成・管理の責務を改めて区別できるようになった。Text Renderingの開発過程でもCPU Pixel LayoutとGPU Storage Formatを分離し、静的Font AssetとGPU Resourceの異なるLifetimeを表現するようにした。

また、Renderer DomainのSource規模が拡大していることを契機として、各Moduleの責務とDirectory配置を見直した。CPU Geometry、CPU Texture、Asset Loader等は必ずしもRendererだけをConsumerとするものではなく、将来的にはCollision / Physics等からの利用も考えられる。

このため、ResourceをすべてRendererの内部概念とする構造を恒久的な方針とはせず、Systemsとは別のDomainとして表現する方向へ変更した。Source規模だけを理由とする分割ではなく、Resourceの責務とConsumerの関係をDirectory Architectureへ反映するための判断である。

```text
現行:
engine/
├── memory/
├── containers/
└── systems/
    └── renderer/
        ├── renderer_backend/
        ├── renderer_frontend/
        └── resources/

将来の方向性（概念図）:
engine/
├── memory/
├── containers/
├── resources/       # Systemsから独立するResource Domain
└── systems/
    └── renderer/    # 描画実行とRenderer固有の責務
```

### Rationale

- Resourceの表現・生成・管理と、Resourceを利用するSystemの責務を区別できる。
- Renderer以外のSystemが同一Resource表現を利用する場合の不自然なRenderer依存を避ける方向で設計できる。
- CPU / GPU Resourceの分離やSemantic Ownerの整理を、今後のDomain再編へ接続できる。
- 現行Text Renderingの実装を大規模なDirectory再編から分離できる。

### Considered Alternatives

- **Resource群を恒久的にRenderer配下へ維持する。** 現時点の主ConsumerはRendererであるが、Resource自身の責務が必ずしもRenderer固有ではないため、恒久的な配置方針とはしない。
- **直ちに現在のResource群をすべてSystems外へ移動する。** Text Renderingの作業Scopeを広げ、GPU依存やOwnershipの問題を配置変更だけでは解消できないため、今回は実施しない。
- **Directory移動と同時に共有RegistryやResource Serviceの最終構造を確定する。** 配置・共有Identity・Lifetime Ownerは独立して判断すべきであり、現在のDecisionだけでは確定しない。

### Consequences

- Text Rendering完了までは現行のResource配置とVertical Sliceを維持する。
- 後続の再編ではResource DomainとRendererのDependency方向、CPU / GPU Resourceの責務、PipelineおよびRegistryの配置とOwnershipを検討する。
- Renderer BackendはApplicationから隠蔽する方針を維持し、Applicationが利用する型をBackendへ移すことで新たな依存を作らない。
- Registryインスタンスの共有、Resource Serviceの具体構造、GPU Resource / Shader等の最終的な配置、Renderer Frontend Configの再編は未確定とする。
- 2026-10-15のRange AllocatorのMemory Domainへの移動、旧Resource Core廃止、Result Domain再編を取り消すものではない。

### Revisit Conditions

- Text Rendering完了後、実際のResource利用経路が揃った段階で具体的な移行計画を策定する。
- Collision / Physics等のConsumerが必要とするResource表現・共有契約が具体化した場合。
- Backend依存を持つResourceとSystems非依存のResourceとの境界が明確になった場合。

### Related Decisions / Documents

- 2026-10-15「Renderer専用ResourceをRenderer Domainへ統合し、Range AllocatorをMemory Domainへ移動する」
- 2026-10-15「Renderer Resource Directory Consolidationの実装完了とResource Core廃止に伴うResult Domain再編」
- 2026-11-24「Renderer Resource Ownershipの再構成は描画Resource群の実装後に再評価する」
- 2026-11-26「TextureのCPU側Pixel RepresentationとGPU側Storage Formatを分離する」
- `design_notes.md`
- `glce_near_term_todo.md`
- `glce_font_text_rendering_workplan.md`
---

## Decision: Font Asset Identityの解決とRuntime Resource管理を分離する

**Status:** Accepted / Implemented（Frontend統合・初回描画済み。Lifetime等の包括的検証は後続）  
**Update (2026-11-30):** FrontendがName / Cell Width / Cell HeightでCatalogを検索し、解決済みAssetをFont Pipelineへ渡す。Text Render ResourceがFont Registryを所有し、現行Font ImportではTexture Unit 0を用いる。Asset Pointer IdentityおよびReference Countの契約は維持する。  
**Update (2026-11-27 / F3):** Text専用Shader / VAOの基本実装が完了した。Asset Pointer Identity、RegistryによるGPU ResourceのOwnership、Pipelineの入力・Lifecycle契約は変更しない。以下のConsequencesにおけるText Shaderを後続Workとする記述は本Decision策定時点の履歴とする。Text Geometry / Draw経路、上位Owner、Backend Context / Texture Unitの具体的運用およびRuntime Verificationは引き続き後続Workで扱う。  
**Date:** 2026-11-27  
**Scope:** Font Catalog / Asset Identity / Resource Registry / Resource Pipeline / GPU Resource Lifecycle / Dependency  
**Updates:** 2026-11-26「Font GPU Resourceの管理には既存Registry Architectureを適用する」

### Decision

Font Name、Cell Width、Cell HeightによるAssetの選択はFont Catalogの責務とする。Font RegistryおよびFont Pipelineは、解決済みの`const font_atlas_asset_t*`を受け取る。

Font Registry内でのResource Identityは、Font Atlas AssetのPointer Identityとする。AssetのFieldやPixel Dataの内容を比較するのではなく、同一Asset ObjectへのPointerであるかによって既存GPU Resourceの再利用を判断する。

```text
Font Catalog
    Font Name + Cell Width + Cell Height
        ↓ Asset Identityの解決
    const font_atlas_asset_t*

Font Pipeline
    resolved Asset + Backend Context + Registry + Texture Unit
        ↓ Resource Operation Orchestration
    Font GPU Resource / Font Registry
        ↓
    Font ID
```

Font Catalogは標準Font Assetの検索機能であり、Pipelineが利用できるAssetの供給元をCatalogに限定しない。ただし、現在の実装対象はOffline生成済みの静的Font Assetであり、Runtime Font Loaderや外部Fontの公開APIを今回追加するものではない。

Registry Entryは以下の関係を保持する。

```text
Font Registry Entry
    borrows  const font_atlas_asset_t* atlas_asset
    owns     texture_gpu_resource_t* gpu_resource
    manages  reference_count
```

Resource NameおよびCell DimensionsはRegistry Entryへ保持しない。`exists` / `acquire` / `register`のすべてで同じAsset PointerをIdentityとして使用する。Reference Count、固定Capacity、GPU ResourceのOwnership Transfer、Font IDによるBorrow / Releaseという前Decisionの管理方式は維持する。

### Context — Registryの検索Keyと登録Keyの非対称性

当初のRegistryでは、Font NameとCell Dimensionsの組み合わせを検索Keyとして使用し、EntryにはResource Name、Asset Pointer、GPU Resource、Reference Countを保持していた。Cell Dimensionsは静的AssetのFieldから取得できるため、重複保持しない設計とした。

しかしこの構造では、`exists` / `acquire`へ渡すCell DimensionsはCallerが指定する一方、`register`で成立するIdentityのCell DimensionsはAssetから決まる。検索に使用する寸法と実際に登録するAssetの寸法とが一致しない組み合わせをAPI上表現できる。

最初に、`exists` / `acquire`にもAssetを渡してCell Dimensionsの供給元を統一する案を検討した。さらに、CatalogがすでにNameとCell Dimensionsから一意の静的Assetを取得する役割を持つことに着目し、RegistryでNameやDimensionsを再解釈する必要そのものを見直した。

現在のGenerated Asset Getterは同じ静的ObjectへのPointerを返す。このためCatalogで解決済みのPointerをそのままRegistry内のIdentityとして使用できる。文字列比較、Name用Storage、寸法の比較、NameとAssetの対応関係をRegistryで管理する必要がなくなる。

この変更は単なる検索処理の最適化ではなく、**Assetの選択とRuntime Resourceの管理を異なる責務として扱うための設計変更**である。

### Font Pipelineの入力と責務

Pipelineの入口をFont Name + Cell Dimensionsとする案も検討した。しかし、この方式ではPipelineがFont Catalogという特定のAsset供給元へ依存することになる。

Font Pipelineの責務は指定されたFont Atlas Assetに対応するGPU Resourceを取得可能にすることであり、どのFontを選択するかを決めることではない。そのため`font_pipeline_import()`は解決済みAssetを直接受け取る。

Importでは、登録済みAssetに対してAcquireを行い、未登録Assetに対してはGPU Resource生成とRegisterを行う。登録成功時にGPU ResourceのOwnershipをRegistryへ移転する。登録前のRecoverable FailureではPipelineが一時所有するGPU Resourceを破棄し、`DATA_CORRUPTED`確定時は既存のFail-stop Policyに従う。ReleaseはRegistryへ委譲する。Pipelineは長寿命Stateを所有しない。

これによりCatalog検索はPipelineの前段で独立して実行できる。将来的に別の供給元が同じAsset表現とLifetime契約を満たす場合、Pipelineを変更せずに利用できる。Application向けAPIがName / Dimensionsを受け取るか、Assetを直接受け取るか、または両方を提供するかはRenderer Frontend統合時に決定する。

### GPU ResourceのLifecycleをfont_gpu_resourceへ集約する

当初、Font用GPU Resourceの生成には`font_gpu_resource_create()`を使用する一方、その破棄にはCallerが直接`texture_gpu_resource_destroy()`を使用していた。

GPU Resourceの実体型は`texture_gpu_resource_t`であるため、この構造でも破棄は可能である。しかし生成側のSemantic APIと破棄側のMechanism APIが異なり、PipelineやRegistryがFont Resourceの破棄方法を知る必要があった。

そのため`font_gpu_resource_destroy()`を追加し、Font用GPU ResourceのCreate / Destroyを同じModuleへ集約する。現在のDestroyは下位のTexture GPU Resource Destroyへ委譲するだけであり、独自のStateやAllocationを追加しない。PipelineのFailure CleanupとRegistryのEntry Deinitializeの双方で、このLifecycle APIを使用する。

独立した`font_gpu_resource_t`は設けない。Font固有のGPU Stateが存在しない現段階では既存型の再利用を維持する。独立した`font_gpu_resource_is_valid()`も設けず、Registryでは既存の`texture_gpu_resource_is_valid()`を利用する。Lifecycleの対称性を確保することと、GPU Resourceの実体型まで隠蔽することは別の判断として扱う。

### Ownership / Identity / Validation Boundary

- Asset ObjectとPixel DataはBorrowされる。少なくともRegistryに登録されている期間中、有効で不変であることをCaller側の契約とする。現在の静的Generated AssetではこのLifetimeを実行期間全体で満たす。
- Pointer IdentityはObject Identityであり、内容の等価性ではない。同一のPixel DataやMetadataを持つ別Objectは別Identityとして扱う。
- RegistryはAssetのFieldをDereferenceせず、Font Name、Cell Dimensions、Glyph LayoutのSemantic Validationを担当しない。各Semanticを直接ConsumeするModuleが必要な契約に従って検査する。
- RegistryはEmpty / Registered State、Reference Count、Borrowed Asset Pointerの存在、Owned GPU ResourceのValidity等、自身の管理契約を検査する。GPU ResourceのAllocation方式への直接依存を除去する前Decisionは維持する。Choco String自体が不要になったため、その所有・Allocation検査もRegistryから除去する。
- 登録するGPU Resourceが指定されたAssetから生成されたものであることは、Registryへ渡す側の契約とする。Pipelineは同じAsset PointerをGPU生成とRegisterへ渡すことによってこの対応関係を成立させる。
- 同一Registryを利用する際のBackend Contextの整合、およびTexture Unitの利用方針は上位Ownerで保証する。登録済みAssetのAcquireでは既存GPU Resourceが再利用され、新たなTexture Unitを指定して再生成することはない。これらの値を新たなRegistry Keyとすることは要求しない。

### Rationale

- Assetの選択に使用するName / Dimensionsと、Runtime GPU Resourceを識別するObject Identityを分離できる。
- 検索と登録のIdentity表現を統一し、検索時と登録時の寸法が異なる状態を作らずに済む。
- RegistryのName用Allocation、文字列比較、Name / Asset間の対応管理を除去できる。
- Pipelineを特定のAsset供給元から独立させ、追加のAbstractionなしで解決済みAssetを利用できる。
- Create / Destroyの対称性によりFont GPU ResourceのLifecycle変更を対応Moduleへ局所化できる。
- 独立したGPU Resource型を先行導入せず、既存のTexture ResourceのMechanismを再利用できる。
- Resource、Registry、Pipelineの責務分離がInclude Dependencyにも反映される。PipelineはCatalog、CPU Texture表現、GPU Format Config、General Allocator等を直接必要としない。RegistryもChoco StringやAssetの完全型を必要としない。不要Includeの整理はこの責務分離の結果であり、Include数を減らすこと自体を設計目的とはしない。

### Considered Alternatives

- **Name + Cell DimensionsをRegistry Keyとして維持する。** Catalogがすでに解決したIdentityを再び表現し、検索と登録で寸法の供給元が異なるため採用しない。
- **Assetを受け取り、そのDimensionsと別途渡されたNameを比較する。** 寸法供給元の非対称性は解消するが、Nameの管理とAsset内容への依存が残るため採用しない。
- **Asset内容の比較やHashによるDeduplicationを行う。** 現在の静的AssetではObject Identityで共有できるため不要である。
- **PipelineでCatalog検索を行う。** 特定のAsset供給元への依存が生じるため、検索を前段へ分離する。
- **Font GPU Resourceの破棄をCallerからTexture GPU Resource APIへ直接委譲する。** Lifecycle APIの抽象化レベルが非対称になるため変更する。
- **独立したFont GPU Resource ObjectとValidatorを導入する。** 現在は独自Stateがなく、既存型の再利用で成立するため導入しない。

### Consequences

- Font Catalog、Font GPU Resource、Font Registry、Font PipelineのModule実装は揃った。
- 前DecisionのName所有、Name / Dimensions検索、Choco String検査、およびPipeline未実装という記述は2026-11-26時点の履歴となる。Reference Count方式とCPU Asset Borrow / GPU Resource Ownの判断は維持する。
- Font Resourceの上位Ownerへの統合、Backend Context / Texture Unitの具体的な運用、Text Shader / Geometry / Draw経路は後続Workで扱う。
- GPUを用いたImport / Acquire / Release / 再ImportのRuntime Verificationは未完了であり、Module実装完了と統合検証完了を区別する。

### Revisit Conditions

- Runtime Font Loading / Hot Reload等によってAsset Objectの安定したIdentityまたは不変性・Lifetimeを維持できなくなった場合。
- 同一AssetについてBackend Context、Texture Unit、GPU Storage Configの異なるGPU Resourceを同一Registry内で管理する具体的な要求が生じた場合。
- Font固有のGPU Stateが必要となり、独立した`font_gpu_resource_t`の導入に実際の価値が生じた場合。
- Resource Domain再編によりCatalog、Registry、Pipelineの配置・Ownership・公開範囲を変更する場合。

### Related Decisions / Documents

- 2026-09-12「Resource Pipelineはstateless orchestrationとして維持する」
- 2026-11-25「固定幅Bitmap FontをOfflineでC Asset化し、静的Catalogから参照する」
- 2026-11-26「Font GPU Resourceの管理には既存Registry Architectureを適用する」
- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`

---

## Decision: UI Text専用Vertex型を使用し、Texture座標を非正規化16bit整数で保持する

**Status:** Accepted / Implemented（初回描画成功。Sampling境界・値域の詳細検証は後続）  
**Update (2026-11-30):** 6頂点のNonindexed Quadを生成するGeometryを統合し、8x16 / 12x24を使用したtest_sceneで基本描画に成功した。Glyph座標導出・型変換・Atlas Validatorの改善は後続Refactoringに移す。  
**Date:** 2026-11-27  
**Scope:** Text Rendering / Vertex Format / Coordinate Representation / Renderer Backend / Memory Efficiency

### Decision

Text Geometryは通常UIの`ui_vertex_t`を共有せず、独立した`ui_text_vertex_t`を使用する。

```c
typedef struct ui_text_vertex {
    vec2f_t position;
    vec2u16_t tex_coord;
} ui_text_vertex_t;
```

Texture座標には0.0〜1.0の正規化UVではなく、左上原点、X右方向・Y下方向を正とする非正規化Logical Atlas Pixel座標を使用する。

CPU / VBO上ではTexture座標を16bit符号なし整数型で保持し、Vertex Attribute取得時に正規化せず浮動小数点型へ変換する。Vertex ShaderからFragment Shaderへは浮動小数点型で渡し、Rasterizerによる補間を利用する。Fragment Shaderは補間後の座標を`floor()`と整数型への変換によってLogical Pixel座標へ変換する。

### Context — Vertex型を共有しない理由

当初、通常UIとTextのVertexはともにPositionとTexture Coordinateを保持し、両者とも`vec2f_t`の組合せで表現できるため、既存の`ui_vertex_t`を共有する案を検討した。

しかし、通常UIとTextは独立したVertical Sliceとして設計されており、VertexのMember構成が同じであっても、同じSemanticや将来の変更要求を持つとは限らない。Shader Program / VAOおよびGeometryの更新方式も独立している。

Phong Materialについては、異なるMesh種別で同じPhong反射特性を利用する具体的な必要性があったため、共通型を採用した。一方、通常UIとTextのVertexについては、共通型であることを要求する具体的な利用関係が存在しない。

このため、構造上の類似性だけを理由とした型の共有は行わず、独立した`ui_text_vertex_t`を設ける判断とした。共通化の判断はMember構成の一致だけでなく、Semantic、実際の利用関係、変更要求に基づいて行う。

実際、その後の設計議論でText側のTexture座標を16bit整数型へ変更することになった。この変更を通常UI側へ波及させずに実施できたことは、Vertex型を独立させたことの具体的な効果である。

### Context — 正規化UVを使用しない理由

当初は通常のTexture Samplingと同様に、正規化UVを使用する方式を検討した。しかし、Packed Font AtlasのFragment Shaderでは、最終的にLogical Atlas上の整数Pixel座標が必要となる。

正規化UV方式と今回の採用方式の違いは以下となる（両方式とも最終的なPixel選択には整数化が必要である）。

```text
正規化UV方式:
    Logical Atlas座標
        ↓ Atlas寸法で除算
    正規化UV
        ↓ Rasterizerによる補間
    補間済みUV
        ↓ Atlas寸法を乗算
    補間済みLogical Atlas座標
        ↓ floor() / 整数型変換
    Logical Pixel座標

採用方式:
    Logical Atlas座標
        ↓ Rasterizerによる補間
    補間済みLogical Atlas座標
        ↓ floor() / 整数型変換
    Logical Pixel座標
```

Text専用Shaderでは通常TextureとのSampling互換性を維持する必要がないため、正規化と逆変換を行う理由がない。このため、Logical Atlas Pixel座標を直接使用する方式を採用した。これにより、座標変換のためだけにAtlas Dimensions Uniformを保持する必要もなくなった。

Logical Pixel座標とGPU Texture上のPhysical Texel座標は同一ではない。1 Texelに水平方向の8 Logical Pixelsを格納する既存Packed表現に従い、`x / 8`で対象Byteを特定し、`7 - (x % 8)`でMSB-firstのBit番号を導出する。各Fragmentは独立してこの処理を行い、Fragment間の実行順序や他FragmentによるShift結果に依存しない。Byte内のMSB-firstという規則はCPUのEndiannessとは別の概念である。具体的なSampling仕様は`font_text_rendering_spec.md`を参照する。

### Context — 整数Storageと浮動小数点補間の分離

CPU側で生成するGlyph Cellの境界は整数座標であり、小数値を保持する必要はない。小数座標が必要になるのは、Rasterizerが各Vertexの座標を補間する段階である。

GLSLではVertex ShaderからFragment Shaderへ整数型の値を渡す場合、`flat`による非補間の受け渡しが必要となる。そのため、整数型のままShader間でTexture座標を渡す方式では、Glyph内部の座標を適切に補間できない。

一方、CPU / VBO上のStorage Formatまで浮動小数点型に固定する必要はない。このため、CPU / VBO上のStorage Formatと、Shader上の演算・補間に使用する型を分離する。

```text
CPU / VBO
    uint16 × 2
        ↓
Vertex Attribute Conversion
    GL_UNSIGNED_SHORT / GL_FALSE
        ↓
Vertex Shader
    vec2
        ↓
Rasterizer
    Floating-point Interpolation
        ↓
Fragment Shader
    vec2 → floor() → ivec2
```

GL33 Backendの`glVertexAttribPointer()`が提供する型変換を利用する。Texture座標のAttributeに`GL_UNSIGNED_SHORT`、Normalizedに`GL_FALSE`を指定することで、整数値を正規化せずfloat型のVertex Shader Inputへ渡せる。このため、Vertex Shaderに整数型Attributeの取得や明示的な型変換を追加する必要がない。

Positionは従来どおりfloat型を維持し、既存UI Shaderと同様のModel / View / Projection Matrixによる変換を使用する。通常UIのVertex FormatやShaderを変更する必要はない。

### Context — 16bit整数型を採用する理由

現在のSpleen Fontの最大Atlas寸法は、32x64 Font、16列×6行の512×384 Logical Pixelsである。8bit符号なし整数型では全Fontの座標を表現できないが、16bit符号なし整数型であればGlyph Cellの境界座標を含めて表現できる。

また、一般的な4 Byte alignmentのABIではVertex DataのMemory Layoutは以下となる。

| Vertex Format | Position | Texture Coordinate | Total |
|---|---:|---:|---:|
| float32 Texture座標 | 8 Byte | 8 Byte | 16 Byte |
| uint16 Texture座標 | 8 Byte | 4 Byte | 12 Byte |

このLayoutでは、同一Vertex数を前提として1 Vertexあたり4 Byte、CPU / VBO StorageおよびVertex Data転送量を25%削減できる。実際のStrideは`sizeof(ui_text_vertex_t)`、Member Offsetは`offsetof()`に従う。この比較はGPU DriverのPhysical Allocationや描画性能の改善を保証するものではない。

16bit整数型の採用は単なるMemory最適化ではなく、CPU側で保持する座標のSemanticにも適合する。座標の格納範囲とShaderにおける演算・補間の精度は別々に決定できる。

### Rationale

- Vertical SliceごとにVertex Formatを独立して変更できる。
- 構造上の類似性だけを理由とした型の共有を避けられる。
- Logical Atlas座標から正規化UVへの変換と、その逆変換を除去できる。
- Storage FormatとShader上の演算型を独立して決定できる。
- Rasterizerによる補間を維持しながらCPU / GPU間のVertex Dataを小容量化できる。
- OpenGLが既に提供するAttribute変換機構を利用できる。

### Considered Alternatives

- **`ui_vertex_t`を共有する。** Semanticおよび変更要求を共有する具体的な必要性がなく、Text固有のVertex Format変更が通常UIへ波及するため採用しない。
- **正規化UVを使用する。** Logical Pixel座標への逆変換と、そのためのAtlas Dimensionsが必要になるため採用しない。
- **float32による座標Storageを維持する。** CPU側で小数座標を保持する必要がなく、16bit整数によるStorage削減が可能なため採用しない。
- **uint32による座標Storageを使用する。** float32に対するStorage削減効果がない。
- **uint8による座標Storageを使用する。** 現行の全Font AtlasのCell境界を表現できない。
- **整数型のままShader間で受け渡す。** `flat`によってRasterizerの座標補間が行われないため採用しない。
- **Vertex Shader内で整数型からfloat型へ明示的に変換する。** 実現可能だが、整数型Vertex Attributeの設定とShader側の変換を必要とする。既存のAttribute変換機構で実現できるため採用しない。

### Consequences

- Text Geometryは`ui_text_vertex_t`を使用する。`choco_math`に`vec2i16_t` / `vec2u16_t`と関連APIを追加し、Renderer Backendに16bit符号なし整数のVertex Attribute対応を追加した。
- GL33 BackendではPositionに`GL_FLOAT`、Texture座標に`GL_UNSIGNED_SHORT`を使用する。Texture座標はNormalized=falseとする。Shader Program / VAOは`ui_text_mesh_shader`が所有し、VBOおよびFont GPU TextureのOwnershipは持たない。
- Geometry生成時にはTexture座標がCell境界を含めて0〜`UINT16_MAX`の表現範囲内にあることを保証する。具体的な検査位置・Result CodeとGlyph Cell / Atlas境界におけるSampling保証はF4で決定する。現行`texelFetch()`にWrap設定による範囲補正を期待しない。
- 本DecisionはFont Atlas Asset自身の寸法型を16bitへ変更するものではなく、通常UIのVertex Formatを変更するものでもない。
- Text専用Shader / VAOおよびVertex Formatの基本実装は完了した。`glce_source_context(20261127-034731).txt`で基本実装を確認し、利用者環境でBuild成功が報告された。その後の最終Review指摘（Position Attribute Typeと各Mesh Shader自身のAllocation Validity検査順序）についても修正完了の報告を受けている。修正後Sourceの再照合・Build再確認、GLSLの実行時Compile / Link、GPU Runtime Verificationは未実施であり、実装完了と統合検証完了は区別する。

### Revisit Conditions

- 現行Vertex Formatの表現範囲を超えるAtlasを使用する場合。
- Glyph Cellの境界として小数座標が必要になった場合。
- 別Graphics Backendで同等のAttribute変換を実現できない場合。
- 実際のProfile結果から別のVertex Formatが必要になった場合。
- 異なるVertical SliceでVertex型を共有する具体的な要求が生じた場合。

### Related Decisions / Documents

- 2026-11-25「UI Text Meshを独立Vertical Sliceとし、Font GPU Textureを専用管理する」
- 2026-11-25「Font GPU AtlasをRGBAへ展開せずPacked Bitmapのまま整数Textureで扱う」
- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`

---

## Decision: Font BitmapはGlyph Maskとして扱い、文字色をUniformで指定する

**Status:** Accepted / Implemented（初回描画成功。半透明等の詳細検証は後続）  
**Update (2026-11-30):** Mesh ValueのcolorをDrawごとにUniformへ設定する。Frame OperationsへBlend Enable制御を追加し、SceneがText描画前に有効化する。Blend / Depth Stateの設計判断は後述の2026-11-30 Decisionを参照する。  
**Update (2026-11-29):** 上位の文字色保持についてはText Meshの`color` Field（`vec4u8_t`）を採用する方針を確定した。Meshの実装、Draw単位でのUniform設定および描画State統合は後続Workで扱う。  
**Date:** 2026-11-27  
**Scope:** Text Rendering / Glyph Mask / Text Color / Shader Uniform / Resource Sharing

### Decision

Font AtlasにはGlyphの形状を表す1bitのMaskのみを格納し、文字色の情報は保持しない。文字色はShader ProgramのRGBA Uniformである`g_text_color`として指定する。

CPU側では`vec4u8_t`を使用し、既存Renderer Backendの`renderer_backend_shader_vec4u8_uniform_set()`によって各成分を255.0fで除算し、0.0〜1.0の浮動小数点RGBAへ変換する。

Fragment OutputのAlphaは、Text ColorのAlphaとGlyph Maskの積によって決定する。

```glsl
color = vec4(
    g_text_color.rgb,
    g_text_color.a * float(pixel_bit)
);
```

Mask=0の場合はAlpha=0、Mask=1の場合はUniformで指定されたAlphaとなる。Mask=1は常に完全不透明であることを意味しない。RGBはMask値にかかわらず`g_text_color.rgb`を使用する。

### Context — Glyph形状と描画時の文字色を分離する

通常のUI描画ではTextureそのものが色情報を持つ。一方、今回のFont Atlasは1bit Bitmapであり、保持しているのはGlyphの形状だけである。

当初の議論では、Textureの色情報とVertexやShaderで指定する色情報との関係を整理した。通常Textureの場合でもVertex ColorやUniformとの合成は可能であり、Textureによって最終的な描画色が固定されるわけではない。しかし、今回のFont Bitmapはそもそも色を保持しないため、Glyph形状と描画時の文字色を独立して扱える。

```text
Font Asset / Packed GPU Texture
    Glyph Mask (0 / 1)
            │
            ├──→ Text Fragment Shader → Fragment RGBA
            │
Text Color Uniform
    RGBA
```

文字色をVertex Dataへ保持する方式も検討可能である。この方式であれば同一Draw Call内の文字ごと、あるいはVertexごとに異なる色を指定することができる。一方、初期Text Renderingではそのような色の使い分けを単一Draw Callで行う具体的な要求がない。

そのため、現在必要な単一色の文字描画についてはUniformによる指定を採用する。Font TextureおよびVertex Dataへ色情報を持ち込まず、同一Font Atlasを異なる色で再利用できる構造とする。

この選択はFont ResourceのIdentityにも関係する。描画時の色が異なってもFont Atlasの形状やGPU Textureは変化しないため、文字色をFont RegistryのKeyやResource Identityへ含めない。既存のAsset Pointer IdentityによるResource共有をそのまま維持できる。

### Rationale

- Glyphの形状と描画時の色情報を独立させられる。
- 文字色ごとにFont AssetやGPU Textureを生成する必要がない。
- 色をFont RegistryのResource Identityへ含めずに済む。
- 同一Geometryに対する色の変更だけでVertex Dataを再生成・再Uploadする必要がない。
- Vertex Formatに色情報を追加せずに済む。
- 既存Renderer BackendのRGBA Uniform設定機構を再利用できる。

### Considered Alternatives

- **Font Textureへ色情報を格納する。** Glyph形状と描画時の色が結合するため採用しない。
- **色ごとにFont Textureを生成する。** 同じGlyph形状を重複保持することになるため採用しない。
- **Per-Vertex Colorを採用する。** 同一Draw内での色の使い分けに有効だが、現時点の要求に対してVertex Dataを増やす必要がない。
- **Shader内で色を固定する。** 描画時の色変更ができないため採用しない。

### Consequences

- `ui_text_mesh_shader`はText Color UniformのLocationを保持し、`ui_text_mesh_shader_text_color_set()`を提供する。Uniform設定は対象Shader Programが選択済みであることを前提とする。
- Font Asset、Font RegistryおよびFont GPU Resourceは文字色を管理しない。`ui_text_vertex_t`にもColor Fieldを追加しない。
- 現行方式では、同一Draw Call中のText Colorは共通となる。異なる色のTextを描画する際のDraw単位、Batching方式、および上位APIでの色の保持・指定方法は後続Workで決定する。
- Glyph MaskからAlphaを生成することと、Framebuffer上で背景と適切に合成することは別の責務である。Alpha=0のFragmentを出力することだけでDepth Write等の影響がなくなるとはみなさない。Alpha Blending、Depth Test / Write、描画Stateの管理責務、Sampler / Texture Unitの具体契約は本Decisionでは確定しない。
- ShaderとText Color設定APIの基本実装は完了しているが、実行時のUniform設定、透過合成、Depth Stateとの整合およびGPU Runtime Verificationは後続Workで確認する。

### Revisit Conditions

- 文字単位またはVertex単位の色指定が具体的な要件となった場合。
- 色の異なるTextを単一Draw CallへBatchingする必要が生じた場合。
- Color Fontや多色Glyphをサポートする場合。
- Anti-aliasing等により2値Mask以外のCoverage表現が必要になった場合。

### Related Decisions / Documents

- 2026-11-25「Font GPU AtlasをRGBAへ展開せずPacked Bitmapのまま整数Textureで扱う」
- 2026-11-27「Font Asset Identityの解決とRuntime Resource管理を分離する」
- 2026-11-27「UI Text専用Vertex型を使用し、Texture座標を非正規化16bit整数で保持する」
- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`
---

## Decision: Memory DomainをCPU Allocator・GPU Allocator・Low-level Allocatorに分離する

**Status:** Accepted / Implemented  
**Date:** 2026-11-29  
**Scope:** Memory Architecture / Directory Structure / CPU and GPU Allocation / Ownership

### Decision

`engine/memory/`をEngine全体のMemory管理基盤として維持し、その内部を以下の3領域へ分離する。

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

- `cpu_allocators/`はCPU-side memoryの用途、lifetime、ownershipおよびaccountingを扱う上位Allocatorを配置する領域とする。
- `low_level_allocators/`はcallerから供給された実Memory Poolを対象とするallocation mechanismの配置領域として維持する。General / Subsystem / Frame Allocatorが内部で利用する。
- `gpu_allocators/`はGPU Buffer等を対象とした論理Byte Rangeのallocation mechanismを配置する領域とする。既存`range_allocator`をここへ移し、`linear_range_allocator`を追加する。

GPU Allocatorという分類は、allocator objectやmetadataの格納先ではなく、管理対象を表す。GPU Allocator自身はCPU上で動作し、objectや必要な管理StorageをGeneral Allocatorから取得する。GPU Bufferの実体、Graphics API Handle、Vertex Data等は所有せず、Graphics APIやRenderer Backendにも依存しない。

GPU Bufferの生成・転送・破棄はRenderer側のBuffer ManagerとRenderer Backendが担当する。Memory Domainへの配置はGPU Resource Ownershipの移管を意味しない。

### Context

Text Renderingの設計では、毎Frame変化し得る文字列からVertex Dataを生成し、Dynamic VBOへ転送する方針を採用した。既存の`range_allocator`は異なるlifetimeのAllocationを個別に解放するためのmechanismであるが、Frame単位で一括して破棄可能なRangeにはLinear Allocationが適していると判断した。

当初は既存`vbo_manager`を用いてText Renderingを実装し、Linear方式のVBO Managerを後で追加することも考えられた。しかし、後からAllocation Strategyを変更すると、Text Meshの参照表現、Resource Lifetime、Resetの責務等にも変更が及ぶ可能性がある。そのため今回のText Rendering Workの中でLinear Range AllocatorとLinear VBO Managerまで実装することとした。

CPU側には既に`linear_allocator`が存在する。しかし、これは実Memory PoolとPointerを扱い、CPU-sideの固定Alignment契約を持つ。GPU側で必要なのはByte OffsetとCapacityによる論理Rangeの管理であり、CPU Pointerの演算やMemory Pool自体を要求する必要はない。既存`range_allocator`も同じ論理Rangeを管理するため、二つをGPU Allocatorとしてまとめることとした。

Directory構成の検討では、CPU側のallocation mechanismまで`cpu_allocators/`の下に含める案も考えられたが、既存`low_level_allocators/`を維持し、General / Subsystem / Frame Allocatorだけを`cpu_allocators/`へ移す構成を採用した。これにより、CPU側の用途・lifetimeを扱う上位Allocatorと、その実装に利用するlow-level mechanismの区別を維持する。

### Rationale

- 管理対象が実CPU Memoryなのか、GPU Buffer上の論理RangeなのかをDirectoryから読み取れる。
- CPU側のPointer / 固定Alignment契約をGPU側の論理Offset管理へ持ち込まずに済む。
- Free List方式とLinear方式のGPU Range管理を同じ領域で扱いつつ、RendererやGraphics APIへの依存を生じさせない。
- GPU Allocator自身のCPU Storageと、管理対象となるGPU Buffer Storageのownershipを区別できる。
- CPU側の上位Allocatorとlow-level mechanismの既存の責務分離を維持できる。

### Rejected Alternatives

- GPU Range Allocatorを引き続き`low_level_allocators/`へ配置する。CPU Memory Poolを扱う既存mechanismと管理対象の異なるGPU Range管理を明示的に分離する方針とした。
- GPU Range AllocatorをRenderer内へ戻す。論理Rangeの割当にはGraphics APIやRendererのSemanticが不要であるため採用しない。
- CPUの`linear_allocator`をそのままGPU Rangeへ使用する。実Memory Pool、PointerおよびCPU Alignmentに関する契約が異なるため採用しない。
- CPU / GPUの全Allocatorを共通Interfaceやvtableへ統合する。現在の具体的利用関係はそのような抽象化を必要としない。

### Consequences

- 既存`range_allocator`のModule / API名と個別Allocation方式は維持する。Directory移動だけを理由に既存VBO Managerのallocation semanticsを変更しない。
- General / Subsystem / Frame Allocatorの配置を`cpu_allocators/`へ更新する。既存のCPU-side ownership、accounting、low-level allocatorへの依存は維持する。
- `engine/memory`をallocation-level validationのtrust rootとする既存方針を維持する。ただしCPU Storageのliveness、GPU論理Rangeの整合性、およびGraphics APIが管理する実Bufferの状態を同一の保証として扱わない。
- Memory Architectureの現行モデルは`memory_model.md`を正本とし、個別API契約は各header / sourceを参照する。

### Revisit Conditions

- GPU以外にも論理Range Allocatorを使用する具体的なDomainが生じ、現在の分類が実態と合わなくなった場合。
- GPU Buffer以外のStorageや異なるdevice memory modelへの対応により、現在のownership / allocation boundaryの再設計が必要になった場合。
- CPU / GPU間で実際に共通のcontractが成立し、独立Moduleを維持するより共通化する方が複雑性を低減できる場合。

### Related Decisions / Documents

- 2026-09-22「メモリ管理基盤を役割別Allocatorで構成し、engine/memory配下へ集約する」
- 2026-10-15「Renderer専用ResourceをRenderer Domainへ統合し、Range AllocatorをMemory Domainへ移動する」
- `memory_model.md`
- `font_text_rendering_spec.md`

---

## Decision: GPU BufferのAllocation StrategyをResource Lifetimeに応じて選択する

**Status:** Accepted / Implemented（Linear VBOのText統合・初回描画済み。Static側は後続設計）  
**Update (2026-12-01):** Static / Dynamicの独立Allocation経路を同一描画Slice内に構成することを合意した。GPU Allocation Strategyの原則は維持する。2026-12-01「Static / Dynamic Renderingを同一Vertical Slice内の独立したResource管理経路として構成する」を参照。  
**Update (2026-11-30):** 現行test_sceneは各FrameのText生成前にFrontend経由でLinear VBOをResetし、複数MeshをUpload後にDrawする。GPU同期の実測・包括的検証は未完了。またGPU論理Alignmentは任意の正整数を許容する方向とし、各Mesh SliceのVBO AlignmentはVertex Stride（sizeof）から内部で決定してApplication側の指定を除く方向を合意した。現行2の累乗制約は変更しておらず、CPU Pointer Alignmentも変更対象としない。具体的な実装は後続Refactoringで行う。Static / Dynamic Textを分離する次期方針は2026-11-30のDecisionを参照する。  
**Date:** 2026-11-29  
**Scope:** GPU Range Allocation / VBO Manager / Frame Lifetime / Rollback / Ownership

### Decision

既存の`vbo_manager`と`range_allocator`を維持し、Linear方式を使用する`linear_vbo_manager`と`linear_range_allocator`を独立Moduleとして追加する。

```text
個別Lifetimeの管理
    vbo_manager
        └── range_allocator
            allocate / individual free

共通Lifetimeの管理
    linear_vbo_manager
        └── linear_range_allocator
            allocate / reset / rollback
```

Text RenderingのVertex DataにはFrame単位のGPU Range Allocationを採用する。Frameを跨ぐ長寿命VBO Objectのlifetimeと、そのVBO内に確保したVertex Rangeのlifetimeは別である。Linear VBO Manager自身を毎Frame生成・破棄することは要求しない。

### Context — なぜLinear Allocationを今回導入するのか

従来のGeometryはRegistryに登録され、異なる時点でimport / releaseされる。個別解放が必要なため、Free List方式のRange Allocatorが適している。

一方、Text Renderingでは表示文字列の変化に応じてVertex Dataを生成・転送する。永続的なGeometry Identityや個別のRange解放を必要としないFrame-localな描画データについて、既存Range Allocatorの探索、Split、Coalesceおよび個別Allocation管理を利用する必要はない。

Linear方式であればAllocationはAlignment計算、Capacity確認、Head更新で成立し、ResetもHeadを先頭へ戻すだけで成立する。Allocation mechanismの処理量は個別Allocation数に依存しない。これはAllocator本体の通常処理についての性質であり、DEBUG / TESTの診断検査やGPU Upload、同期を含む描画全体の実測性能を保証するものではない。

当初はLinear方式の導入をText Rendering完成後に延期する案もあったが、一時的なFree List方式に合わせてText Renderingを構築し後から変更するより、今回必要なAllocation Strategyを先に整備する方が手戻りを減らせると判断した。

### Linear Range Allocator

主要な内部stateは`capacity`と`head_offset`であり、`capacity`は生成後に変更しない。

Allocationでは要求された2の累乗Alignmentに従って現在のHeadを切り上げ、要求Sizeと加算時のOverflowおよびCapacityを確認してからHeadを更新する。返却値はByte Offsetであり、要求Size自体をAlignmentの整数倍へ丸める方式ではない。Alignment Paddingも消費Rangeに含まれる。

Individual freeやper-allocation metadata、Allocation Identityは持たない。ResetではHeadを0へ戻す。RollbackはCaller-ownedな次のSnapshotを使用する。

```c
typedef struct linear_range_allocator_rollback_point {
    size_t offset;
} linear_range_allocator_rollback_point_t;
```

Rollback時はSnapshotのOffsetが現在のHead以下であることを確認し、Headのみを復元する。同じ位置へのRollbackも許容する。

当初はRollback Pointに`capacity`を保持し、それも復元する案を検討した。しかしCapacityはAllocatorのlifetime中不変であり、別AllocatorのSnapshotによってCapacityが変更されるとVBO容量とのRelationを壊し得る。Capacityは復元対象から除外した。

AllocatorへのPointerをRollback Pointに保持し、取得元のIdentityを検査する案も検討したが、今回はOffsetのみの表現を選択した。IdentityやGenerationの追跡は行わず、次をCaller Contractとする。

- 同一Allocatorから取得したRollback Pointを使用する。
- Resetを跨いで使用せず、先行Rollbackによって無効化されたPointを再使用しない。
- Pointの内容をCallerが任意に変更しない。
- Rollbackで無効になったRangeを以降使用しない。

現在のHeadとの大小関係の検査は、Pointの出所やhistorical livenessを証明するものではない。

### Linear VBO Manager

Linear VBO ManagerはBackend ContextをBorrowし、ConfigをValue Copyし、Linear Range AllocatorとRenderer Backend VBOをOwnする。既存`vbo_manager`と同じBuffer Manager Domainに属し、共通Result型を利用するが、両者の共通interfaceやvtableは設けない。

Configは`vbo_size`、`base_align`、`buffer_usage`を保持し、個別Allocation数の上限は設けない。Manager側でAlignmentを固定し、書込みSizeを`base_align`の整数倍に制約する。これにより通常の連続WriteでAlignment Paddingを必要としない構造を維持する。

`write()`はVertex Dataを転送し、成功時にByte Offsetを返す。Vertex型やStride、`draw_range_t`への変換はManagerの責務に含めない。同一Vertex型専用BufferにおけるStrideとの整合は上位Moduleが保証する。

Write前にRollback Pointを取得し、Allocation、Bind、Subload、Unbindを行う。Allocation後にRecoverable Failureが発生した場合は、Manager自身がAllocation状態をRollbackし、必要に応じてBinding状態を復旧する。成功時だけOffsetをOutputする。

途中までAllocationされたかどうかを`out_allocated_`等でCallerに伝え、Callerへ後始末を要求する案は採用しない。AllocationとUploadを組み合わせたOperationのFailure Handlingは、それを担当するManager内部で完結させる。

Rollbackは論理Allocation状態の復元であり、GPU Bufferへ転送済みのByte Dataの復元ではない。復旧不能なinternal state failureは`DATA_CORRUPTED`として扱い、確定後は既存Fail-stop Policyに従う。

`reset()`は論理Rangeを一括で再利用可能とするOperationである。GPU Storageの解放・消去・再生成やGPU Commandの完了を意味しない。旧Rangeを安全に再利用できる時点、Reset AuthorityおよびGPU Synchronizationの具体契約はText Renderingの統合時に決定する。

### Rationale

- 個別解放が必要なResourceと、一括解放可能なResourceのAllocation Strategyを独立に選択できる。
- Linear方式の通常AllocationとResetを単純なHead操作として維持できる。
- Frame-localな描画Dataに永続的なAllocation Identityや個別Freeを要求せずに済む。
- VBO ManagerがAllocation Strategyを内部に閉じ込め、上位ModuleにFailure途中の状態を公開せずに済む。
- 既存VBO Managerを利用する長寿命Resourceの契約を変更せずにText Renderingを追加できる。

### Rejected Alternatives

- 既存VBO ManagerをLinear方式に全面置換する。任意順序の個別解放を必要とするResourceに対応できなくなるため採用しない。
- 一時的にFree List方式でText Renderingを完成させ、後からLinear方式へ変更する。Lifetimeと描画Resourceの設計を先に確定する方針とした。
- 既存ManagerへStrategy切替を組み込み、個別FreeとResetを共通APIにする。現時点では異なる契約を独立Moduleで表現する方針とした。
- Rollback PointにCapacityの復元責務やAllocator Identity / Generationを持たせる。Capacityは不変とし、Pointの出所・lifetimeの保証は当面Caller Contractへ委ねる。
- Recoverable Failure時のAllocation復元をCallerへ委譲する。Manager自身のOperation Boundaryへ閉じる方針とした。

### Consequences

- `linear_range_allocator`と`linear_vbo_manager`の実装をText Rendering Work中に追加した。Text Rendering側への接続は後続Workで行う。
- Manager自身のAllocation方式はそのModule内部の実装詳細とし、上位Moduleは対応するValidatorへ委譲する。Automatic Validationの実行位置は`validation_policy.md`に従い、各APIのsemantic consumptionや診断価値から決める。既存下位Validatorへの横断適用は独立した後続Workとする。
- 使用量取得・Diagnostic APIの追加は後続Workとする。
- 実装完了は、最終修正後の全体Build / Link、Failure Injection、GPU Runtime Verification、性能測定の完了を意味しない。

### Revisit Conditions

- Frame内での個別Range解放が必要になった場合。
- Rollback Pointの出所やGenerationの自動検出が具体的な要件となった場合。
- GPU同期やUploadの実測結果からBuffer Strategyの変更が必要になった場合。
- 異なるBuffer Manager間で共通の利用契約が具体的に成立し、抽象化の価値が確認された場合。

### Related Decisions / Documents

- 2026-09-27「Linear Allocatorはper-allocation metadataを持たないbump allocatorとする」
- `memory_model.md`
- `validation_policy.md`
- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`

---

## Decision: Text Geometryと描画用Text MeshのLifetimeを分離する

**Update (2026-12-08):** 当時の設計・実装記録を維持する。現行Static / Dynamicの実装状況、CPU Allocationの保留、所有権・API契約は本書末尾の2026-12-08 Decisionsを優先する。

**Status:** Partially Superseded（CPU Geometry表現を2026-11-30 Decisionで変更。CPU / GPU Lifetime分離とMesh Valueの原則は維持）  
**Update (2026-12-01):** Geometry Registryを設けない判断およびDraw Rangeを直接保持するMesh案はFrame-localな経路に関する当時の判断である。Static側のRegistry・Mesh表現は改めて検討する。CPU / GPU Lifetime分離は維持する。2026-12-01「Static / Dynamic Renderingを同一Vertical Slice内の独立したResource管理経路として構成する」を参照。  
**Update (2026-11-30):** 下記の文字列を保持するOpaque Object案は実装時に変更した。現行ui_text_mesh_geometry_tはVertex Arrayを所有し、入力文字列を生成処理中のみBorrowする。Meshの実Field名はrange。Render Packetへの統合は未実施。2026-11-30「Text Geometryは一時Vertex Resourceとし、複数文字列を一括生成する」を参照する。  
**Date:** 2026-11-29  
**Scope:** UI Text Geometry / Mesh Value / Borrow / Draw Range / Render Packet / Frame Lifetime

### Decision

Text Geometryは文字列をBorrowするOpaque Objectとし、基本Data Modelを以下とする。

```c
struct ui_text_geometry {
    size_t char_count;
    const char* text;
};
```

`char_count`は`choco_string`の長さの契約を踏襲し、終端NULを含まない。Text Geometryは文字列自体のOwnershipを取得しない。また、Font ID、文字色、恒久的なVertex Arrayを保持しない。文字列の有効なlifetimeと参照可能な内容はCallerの契約とする。文字列更新時のAPIや詳細な契約は実装時に決定する。

描画用のUI Text MeshはValue Typeとして、以下の情報を保持する方針とする。

```c
typedef struct ui_text_mesh {
    draw_range_t draw_range;
    uint16_t font_id;
    vec4u8_t color;
} ui_text_mesh_t;
```

上記は合意したData Modelであり、現時点で実装済みの型定義を表すものではない。

Font IDはGeometryではなく、Materialに相当する描画Resourceの参照情報としてMesh側へ配置する。文字色もMesh側へ置き、Font AtlasおよびVertex Dataへ埋め込まない。

Text Geometryから解決済みFont Atlas情報を用いて一時Vertex Dataを生成し、Linear VBO ManagerへUploadする。取得したByte OffsetとVertex CountからDraw Rangeを構成する。描画時はDraw Range、Font ID、Colorおよび描画用Matrixを利用し、CPU側文字列やText GeometryをDraw Inputとして要求しない。

### Context — Render Packetを軽量に維持する

既存Render PacketはMesh Valueと描画用Model MatrixをCopyして保持する。Text Renderingでも同じ描画Requestの構造を維持したい。一方、文字列は可変長であり、Render Packetが文字列本体をCopy / Ownする方式では、PacketのStorage、Lifetime、Cleanupに新たな責務が生じる。

文字列をDraw時の追加Inputとして受け取る方法も検討したが、既存MeshとRender Packetの構造との整合が低下する。そこで文字列をBorrowするText Geometryを設け、文字列本体は描画用Packetの外へ置く方針とした。

さらにMeshがText Geometryを直接参照する構成も検討した。しかしRenderer Frontendが最終的な描画に必要とするのはGPU上の描画対象範囲とFont、Colorであり、Upload後もText Geometryを参照させる必然性はない。

このため、Text MeshはGeometry ObjectやGeometry IDではなく`draw_range_t`を保持する。Text Geometryの生成・文字列のBorrowと、GPU Rangeの生成・描画を分離することで、CPU DataのlifetimeをRender Packetまで延長する必要をなくす。

```text
Borrowed string / UI Text Geometry
            + resolved Font Atlas Asset
                       ↓
              temporary Vertex Data
                       ↓
              Linear VBO Manager
                       ↓
                   Draw Range
                       + Font ID / Color
                       ↓
                  UI Text Mesh
                       + Model Matrix
                       ↓
                  Render Packet
                       ↓
                  Text Draw
```

Text専用Geometry Registryは設けない。Frame単位で生成するVertex Rangeに長寿命Geometry IdentityやRegistryによる個別Releaseを要求しないためである。既存のFont Registryは引き続きFont GPU ResourceのIdentityとReference Rightのauthorityとなる。

### Rationale

- 文字列をCopy / Ownする責務をRender Packetへ持ち込まずに済む。
- 既存Render PacketのMesh ValueとMatrixを保持する構造を維持できる。
- 文字列のBorrow、Glyph配置、Vertex生成と、最終的なDrawの責務を分離できる。
- FontとColorを描画Resource情報としてMesh側に置き、文字列自体の表現から分離できる。
- Uploadが完了した後はCPU側文字列やGeometryのlifetimeをDrawまで延長する必要がない。
- Frame-localなGPU Rangeを管理するためだけにGeometry Registryを新設せずに済む。

### Rejected Alternatives

- Render Packetが文字列StorageをCopy / Ownする。可変長DataのStorage / Lifetime管理をPacketへ持ち込むため採用しない。
- Draw時に文字列を追加Inputとして渡す。既存MeshとPacketの描画Request構造との整合性を優先した。
- Text MeshがCPU Geometryを保持またはBorrowする。Upload後のDrawにCPU Geometryのlifetimeを要求する必要がないため採用しない。
- Font IDをText Geometryに保持する。文字列の表現とMaterialに相当する描画Resource参照を分離する方針とした。
- Text専用Geometry RegistryによってFrame-local RangeのIdentityと個別Releaseを管理する。現行のFrame単位Allocation方針では必要としない。

### Consequences

- `ui_text_geometry`のOpaque Objectと文字列取得APIを実装する。文字列の更新方法・具体Signatureは後続の設計で決定する。
- 一時Vertex DataのStorage取得元、Vertex Topology、Glyph Cell境界とSampling保証、空文字列・改行・Tab・非対応文字・最大文字数等の入力契約は未確定である。
- `draw_range_t`はGPU上の描画範囲を表すValueであり、Allocation Ownershipや永続Identityではない。Frame ResetやRollbackで無効となったRangeを描画へ使用しない。
- Vertex生成に使用したFont AtlasとMeshの`font_id`によって解決されるAtlasが一致し、描画時まで対応するFont Resourceの利用権が維持されることが必要となる。
- GPU Rangeを再利用するTiming、Reset Authority、GPU同期、Font Registryの具体的上位Owner、Sampler / Texture Unit、Blend / Depth Stateの統合は後続Workで決定する。
- 通常UI Meshや既存の長寿命GeometryのRegistry / Ownership契約は変更しない。

### Revisit Conditions

- 長期間変化しないText GeometryのCacheや個別Releaseを必要とする具体的な用途が生じた場合。
- Borrowed stringのlifetimeをCallerが管理できない具体的な利用形態が必要になった場合。
- Render PacketをFrame間で保持・再利用する契約へ変更した場合。
- Batchingや文字単位のMaterial / Color指定等によりText MeshのData Modelの再設計が必要になった場合。

### Related Decisions / Documents

- 2026-11-25「UI Text Meshを独立Vertical Sliceとし、Font GPU Textureを専用管理する」
- 2026-11-27「UI Text専用Vertex型を使用し、Texture座標を非正規化16bit整数で保持する」
- 2026-11-27「Font BitmapはGlyph Maskとして扱い、文字色をUniformで指定する」
- `font_text_rendering_spec.md`
- `glce_font_text_rendering_workplan.md`


---

## Decision: Text Geometryは一時Vertex Resourceとし、複数文字列を一括生成する

**Update (2026-12-08):** 当時の設計・実装記録を維持する。現行Static / Dynamicの実装状況、CPU Allocationの保留、所有権・API契約は本書末尾の2026-12-08 Decisionsを優先する。

**Status:** Accepted / Implemented（初回描画成功。Geometryの最終構造は後続Refactoringで再評価）  
**Update (2026-12-01):** 初回実装記録は維持する。Static / DynamicのCPU Allocation経路を分離する方向は確定したが、具体的Allocator・CPU Geometry Objectの要否は未確定。GeneratorとGeometry Objectの責務分離案はEBO導入後に再評価する。2026-12-01「Static / Dynamic Renderingを同一Vertical Slice内の独立したResource管理経路として構成する」および`glce_text_rendering_refactoring_candidates.md`を参照。  
**Date:** 2026-11-30  
**Scope:** Text Geometry / Mesh Value / CPU Storage / GPU Upload / Batching

### Decision

2026-11-29に検討した文字列をBorrowして保持するText Geometry Object案を変更し、現行の`ui_text_mesh_geometry_t`は`vertex_count`とowned `ui_text_vertex_t`配列を保持する一時CPU Geometryとする。入力文字列・開始座標・Font Atlas Assetは生成中にのみ利用し、Geometryや描画用Meshには保持しない。

1回の生成操作は複数のNUL終端文字列と、それぞれの先頭Glyph Cell左下座標を受け取る。各文字列は独立した位置へ配置できる。同一Font / Color / Model Matrixで描画できる複数文字列を、1つのVertex ArrayおよびDraw Rangeへまとめられる構造とした。初期実装では1 Glyphを6 VertexのNonindexed Triangle Listで表し、X方向の移動に`advance_x`を使用する。EBOは初回描画の前提としない。

CPU Geometry本体とVertex ArrayはGeneral Allocatorから取得する。Frontendは生成、Vertex ArrayのBorrow、Linear VBO ManagerへのUpload、GeometryのDestroyを一連のOperationとして行う。専用Geometry Pipelineはまだ設けない。Byte OffsetをVertex Strideで除算してVertex単位のDraw Rangeを構築する。

```c
typedef struct ui_text_mesh {
    draw_range_t range;
    uint16_t font_id;
    vec4u8_t color;
} ui_text_mesh_t;
```

Fontの利用権はScene等のCallerがFont Import / Releaseで管理する。Mesh ImportそのものはFontのReference Countを増やさない。CPU Geometryと文字列のlifetimeをGPU Drawまで延長せず、GPU Rangeと対応するFont利用権は最後のDrawまで維持する。

### Context / Rationale

文字列を保持する中間Objectを設けるより、文字列と配置から直接Vertex Arrayを構築した方が、今回必要な操作を単純に表せる。画面上で離れた複数の文字列も、描画条件が同じであれば一括Upload / Drawできる。Draw時にCPU文字列やGeometryの再参照を要求せず、Mesh Valueと描画用Matrixだけで描画要求を表せる方針は維持する。

CPU側のAllocatorやGeometry Object / Pipelineを先に再設計すると、未確認の利用形態を前提にArchitectureを固定する危険がある。そこでGeneral Allocatorと毎FrameのUpload方式でまず描画を完成させ、実際のUI Sceneの要求を得てから再評価する。

### Consequences / Revisit Conditions

- `test_scene`ではFont 8x16 / 12x24、別々の色、複数MeshのUploadとDrawを用いた初回描画に成功した（利用者報告）。複数文字列を1 Importにまとめる機能の表示検証は未実施。
- 文字列を保持する旧Geometry案は現行仕様としない。Geometryの最終表現、CPU Allocator、Pipeline、Render Packet統合は次期Workで決定する。
- 現行の全空文字列・ASCII外等の入力契約と、Glyph座標・型変換・Failure Handlingの詳細は`font_text_rendering_spec.md`およびSourceを参照する。

---

## Decision: Static TextとDynamic TextのGPU AllocationおよびFrontend APIを分離する

**Update (2026-12-08):** 当時の設計・実装記録を維持する。現行Static / Dynamicの実装状況、CPU Allocationの保留、所有権・API契約は本書末尾の2026-12-08 Decisionsを優先する。

**Status:** Accepted Direction / Implementation Pending  
**Update (2026-12-01):** GPU Allocationと公開APIの分離方針を維持し、CPU Allocation経路の分離、同一Slice、Shader Program / Font Registry共有、VAO分離を追加で確定した。2026-12-01「Static / Dynamic Renderingを同一Vertical Slice内の独立したResource管理経路として構成する」および2026-12-01「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」を参照。以下の未確定事項のうち今回決まった部分は新Decisionを優先する。  
**Date:** 2026-11-30  
**Scope:** Text Resource Lifetime / GPU Allocation / Public API

### Decision

Static / Dynamicの区別は文字列の不変性ではなく、GPU Vertex ResourceをFrame間で維持するか、共通Lifetimeで一括Resetするかに基づく。

- Static Textは既存VBO Manager / Range Allocatorによる個別Lifetime・個別Releaseを利用する方向とする。
- Dynamic TextはLinear VBO Manager / Linear Range Allocatorを利用し、Frame単位の生成・Upload・一括Resetを基本とする。
- Renderer Frontendにそれぞれの用途を明示的に選択できるAPIを設ける。Engineが文字列の変更を暗黙検出して分類する方式を前提としない。

### Context / Rationale

現在の暫定実装では固定文字列も毎Frame生成・Uploadする。Frame Resetで旧Rangeの利用権が失われる以上、変更されない文字列を次Frameでもそのまま描画することはできない。一方、個別Lifetimeを持つGPU Rangeなら、変更されないVertex Dataを維持できる。色やModel Matrixの変更はVertex Dataの再生成と必ずしも結び付かない。

単一Linear VBO内に長寿命PrefixとFrame-local領域を混在させる案は採用せず、異なるLifetimeを独立したAllocation Strategyへ分離する方向とした。

### Consequences / Revisit Conditions

Static側のRegistryの要否、Mesh型、更新API、Font Registryの共有、Shader / VAO / VBOのOwner、CPU StorageのAllocator、Reset Authority、GPU同期等は未確定。専用UI Text Sceneの実需要に照らして決定する。現行実装が既にStatic Textを提供しているわけではない。

Related: `glce_text_rendering_refactoring_candidates.md` R-09 / R-10、A-01〜A-05。

---

## Decision: BlendingをFrame Operationsとして提供し、描画Stateの決定をApplication / Sceneに置く

**Status:** Accepted / Implemented（初期Alpha Blending。Render Passは保留）  
**Date:** 2026-11-30  
**Scope:** Renderer Backend / Frontend / Rendering State / Application / Scene

### Decision

BlendingはText Shader固有の機能ではなくFramebufferへのColor合成に関するRendering Stateであるため、既存Depth Testと同様にRenderer Backend Frame Operationsへ追加し、Frontendから操作できるようにする。GL33 Concreteでは有効時に`glEnable(GL_BLEND)`と`glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)`を設定し、無効時に`glDisable(GL_BLEND)`を行う。当面はBlend Equationの初期値`GL_FUNC_ADD`を使用する。

`application_run()`は毎Frameの描画開始時にDepth Testを有効、Blendingを無効に設定する。Sceneは必要な描画処理に合わせてBlending等を変更する。Text Draw API自身はBlendingを暗黙に有効化しない。次の描画処理の開始時に必要なStateが成立することを重視し、毎Drawの機械的な復元を要求しない。

### Context / Rationale

Text Fragment ShaderはMask 0でもRGBに文字色を出力する。Blending無効ではAlpha 0でもRGBが上書きされ、Glyph Cell全体が塗りつぶされる。通常のStraight Alpha合成によりMask 0ではDestination RGBを維持し、Mask 1ではUniform Alphaに応じて文字色を合成できる。半透明UI等にも共通する操作なので、Text専用機能にはしない。

初回描画では3D CameraのProjectionを使用し、Blending無効かつAlpha 0であったため巨大な赤い矩形が表示された。Text用Identity View / Pixel座標Projection、Blending有効化、Alpha 255への修正により文字描画が成立した。これによって3D Cameraと独立したUI座標系の必要性も明確になった。

### Consequences / Revisit Conditions

- 現行のBlend Functionは固定。一般Blend Mode、Blend Equation、RGB / Alpha個別合成、Depth Write制御、Render Pass Architectureは先行導入しない。
- Alpha 0でもDepth Testが有効でDepth Writeされる条件ではDepth Bufferへ影響し得る。現行test_sceneはDepth Testを有効のまま使用しているため、OverlayのDepth Stateは次期Sceneで明示的に検討する。
- 画面直接描画のRGB合成を当面の対象とする。Offscreen合成や半透明3D等の具体的な要求が生じた時点で再評価する。
- Render Pass導入は既存TODO-065の将来課題とする。

### Related Documents

- `font_text_rendering_spec.md`
- `glce_text_rendering_refactoring_candidates.md`
- `glce_todo.md`

---

## Decision: Static / Dynamic Renderingを同一Vertical Slice内の独立したResource管理経路として構成する

**Update (2026-12-08):** 当時の設計・実装記録を維持する。現行Static / Dynamicの実装状況、CPU Allocationの保留、所有権・API契約は本書末尾の2026-12-08 Decisionsを優先する。

**Status:** Accepted / Implementation Pending  
**Date:** 2026-12-01  
**Scope:** Renderer Architecture / Vertical Slice / CPU・GPU Allocation / Static・Dynamic Resource Lifetime / Public API

### Decision

GLCEでは描画方式の違いをMesh Vertical Sliceの基本的な分離基準とする。同一の描画方式においてResource LifetimeやAllocation / Release方式が異なることだけを理由に、Static / Dynamicを独立した描画Sliceへ分割しない。

UI TextではStatic / DynamicでVertex Format、Shader Program、Font Atlasの意味およびSampling方式が共通であるため、同一UI Text Mesh Render Resource内に両方のResource管理経路を設ける。

- Shader ProgramとFont Registryは同一Slice内で共有する。通常UIや他の描画SliceとのRegistry共有を意味しない。
- Static / DynamicのCPU側Allocation経路を分離し、それぞれのStorage Lifetimeに適したAllocatorを使用する。具体的なAllocator、Instance Owner、容量、Reset Timingは後続設計で決める。独立した物理Backing Poolを必須とはしない。
- GPU側はStatic用VBO Manager / Range AllocatorによるFrame間の保持・個別Releaseと、Dynamic用Linear VBO Manager / Linear Range AllocatorによるFrame単位のRange管理・一括Resetを分離する。
- Static / Dynamicそれぞれに対応するVBOとVAOを設ける。VAOのOwnerは次のDecisionに従う。
- Renderer Frontendの公開APIはImport等のLifetimeに関わる操作をStatic / Dynamicで区別する。Applicationが意図するLifetimeを明示的に選択する。具体的名称・Signature・Mesh型・Reference Right・Resetの公開範囲は未確定。

Static / Dynamicという分類は文字列の不変性ではなくGPU Vertex ResourceのLifetimeに基づく。選択変更時のみ変わる説明文も、必要に応じてStaticとして保持し更新できる。ColorやModel Matrixの変更はVertex Dataの再生成を必ずしも要求しない。CPU側一時StorageのLifetimeはGPU Rangeと一致する必要はない。

概念的なTarget（Index管理、Registry、CPU Allocatorの詳細は未確定）:

```text
Renderer Frontend
└── UI Text Mesh Render Resource
    ├── Shader Program / Uniform management  [shared]
    ├── Font Registry                        [shared]
    ├── Static path
    │   ├── CPU Allocation path
    │   ├── VAO
    │   └── VBO Manager / Range Allocator
    └── Dynamic path
        ├── CPU Allocation path
        ├── VAO
        └── Linear VBO Manager / Linear Range Allocator
```

### Context

初回Text Renderingでは固定文字列も毎Frame生成・Uploadする暫定経路で描画を成立させた。専用UI Text Sceneの固定表示・選択変更時の表示更新を検討すると、同じ描画方式で異なるLifetimeを必要とすることが明確になった。

Static / Dynamicを別々のVertical Sliceにする案ではProgram、Font Registry、Vertex Layout等まで独立させることになる。一方、同一Sliceにしても、CPU / GPU ResourceのAllocationと解放の契約は別々に保てる。今後のDynamic Point Renderingでも同じ問題が生じるため、Text固有の例外ではなくRendererの設計原則として採用する。

当初は`ui_text_mesh_geometry_create()`からVertex生成を`geometries/generators`へ分離し、Geometry側を`create_from_vertices`へ変更する案を検討した。しかしStatic / Dynamicの構造とIndexed Geometry導入によってGeneratorのOutputやGeometry Objectの要否が変わり得る。具体的なModule / APIを先行固定せず、基盤を整えた後に検討する。

### Rationale

- 描画方式が同じResourceに対して、Lifetimeの差だけで描画Sliceを重複させずに済む。
- CPU / GPUそれぞれについてResource Lifetimeに適したAllocationと解放方式を選べる。
- Static Resourceの不要な毎Frame再生成・再Uploadを避け、Dynamic ResourceにはLinear Allocationの利点を活用できる。
- 内部でProgramやFontを共有しても、公開APIからLifetime Contractを明示できる。
- 将来Dynamic Point等にも同じ原則を適用し、既存Slice間の独立性を維持できる。

### Rejected Alternatives

- Static / Dynamicを別のVertical SliceにしてProgramやFont Registryまで分離する。描画方式が同じである以上、Lifetime管理の差はSlice内で表現できる。
- 単一Linear VBO内に長寿命領域とFrame-local領域を混在させる。個別Releaseと一括Resetの異なる契約を同じAllocation経路に持ち込むため採用しない。
- 文字列の変化をEngineが暗黙検出しStatic / Dynamicを決める方式を基本とする。Applicationが意図するLifetimeを公開APIで表現する方が契約を明確にできる。

### Consequences

- 将来のDynamic Point Renderingにも本原則を適用する。ただし全SliceにStatic / Dynamic双方を直ちに実装することは要求しない。
- Static側Registry、CPU Geometryの保持有無、Generatorの出力形式、Pipeline、Mesh型、Font利用権、GPU同期、Render Packet統合、UI座標系は未確定とする。
- TODO-080（Shader / VAO Ownership Refactoring）とTODO-002（EBO基盤）を先行し、TODO-076を再開する。専用UI Text Scene完成まで既存test_sceneのText描画を回帰確認に用いる。
- Render Pass、RegistryのSlice横断共有、Resource Domain再編、GPU Error Handling全体の設計は独立Workとする。

### Revisit Conditions

- 同じ描画方式でもStatic / DynamicでVertex LayoutやShader処理、描画契約が本質的に異なる具体的要件が生じた場合。
- 実測または具体的なLifetime / Capacity要件から、Allocation経路や共有Resourceの構成を再検討する必要が生じた場合。

### Related Decisions / Documents

- 2026-11-29「GPU BufferのAllocation StrategyをResource Lifetimeに応じて選択する」
- 2026-11-30「Static TextとDynamic TextのGPU AllocationおよびFrontend APIを分離する」
- `memory_model.md`
- `glce_text_rendering_refactoring_candidates.md`
- `design_notes.md` / `glce_todo.md`

---

## Decision: VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する

**Status:** Accepted / Implemented（VAO Ownership移管・Validation Responsibility整理。GPU Error Handling等は後続Work）  
**Date:** 2026-12-01  
**Update:** 2026-12-02  
**Scope:** Renderer Frontend / Mesh Render Resource / Shader / VAO / VBO / EBO / Ownership

### Decision

VAOのStorage / Lifecycle Ownerを各Mesh ShaderからRenderer Frontend配下の対応するRender Resourceへ移す。Shader ModuleはShader ProgramとUniform関連State / Operationを担当し、VAOやVBOの存在を前提としない。Render ResourceはShader、VAO、VBO Manager、対応するRegistry等を直接所有してCompositionする。VBO ManagerにはVertex LayoutやVAO Bind等の描画責務を持たせない。

```text
Before: Render Resource             After: Render Resource
        ├── Shader                         ├── Shader
        │   ├── Program                    │   └── Program / Uniform
        │   └── VAO                        ├── VAO
        ├── VBO Manager                    ├── VBO Manager
        └── Registry(s)                    └── Registry(s)
```

対象は現行のLine / Point / UI / Untextured / UI Textの全5 Shader Module。VAOの生成・Attribute設定・Bind・破棄のOrchestration、Resource間の構成・Ownership管理、およびFrontend自身のOperationにおけるFailure HandlingをFrontend側の責務へ移管する。Vertex LayoutとShader入力仕様の整合は維持する。

現行実装では、各Render Resourceの構築処理と`*_mesh_shader_attribute_initialize()`を`renderer_frontend.c`のprivate helperとして維持する。Shader Attributeの初期化処理はShaderの入力仕様に従うが、VAOとVBOの構成を行うためShader Moduleには置かない。将来のRenderer Frontend Refactoringでは、各`*_mesh_render_resource`を独立Moduleとして抽出し、対応するAttribute初期化処理もそのModuleのprivate helperへ移す方向とする。

### Context — VAOとShader Programの関係

OpenGL 3.3では、Shader ProgramのUniform StateとVAOのVertex Input Stateは独立している。`glVertexAttribPointer()`はその時点でBindされた`GL_ARRAY_BUFFER`をAttributeの参照先としてVAOに記録する。後で別のVBOを`GL_ARRAY_BUFFER`へBindするだけでは、既存Attributeの参照先は変わらない。

Static / DynamicでProgramやUniformが同じでも、異なるVBOを使用する場合は対応するVertex Input Stateが必要となる。単一VAOを切替のたびに再設定することも可能だが、各VBOに対応するVAOを初期化時に構成しておけば、描画時にVAOをBindするだけで切り替えられる。GLCEではStatic / Dynamic用にVAOを分ける方針を採用し、Shaderが複数VAOを持つのではなくRender Resourceにその構成を閉じる。

またEBOの`GL_ELEMENT_ARRAY_BUFFER` BindingはVAO Stateに属する。EBO導入後はVAOとVertex / Index Bufferの対応関係を構成する必要があり、ShaderからのVAO分離はこの基盤としても有効である。ただしEBO Managerの構成、Static / Dynamic間のIndex Storage共有可否、Indexed / Non-indexed Drawの表現は本Decisionで固定しない。

### Context — 過去Decisionとの関係

2026-10-19のRenderer Resource Lifecycle再編では、VBO ManagerとVAOをResource Managerへ集約する案を検討した。しかし`vao_bind()`という描画OperationまでResource Managerへ移すことになり、Resource管理と描画責務の混在を避けるため、VAOをShaderに残した。ShaderはVBOを一時Borrowし、VBO Manager自体は所有しない方式を採用した。

その後、独立Resource Managerを廃止してRenderer FrontendをComposition / Ownership Rootとし、Draw操作もFrontendに集約した。現在はResource Managerへ描画Operationを移す必要がなく、Render ResourceがShader・VAO・VBO Managerを所有し、Frontendが描画をOrchestrateできる。今回の判断は旧却下理由を撤回するものではなく、上位のOwnership構造が変わり、旧案の問題を回避できるようになったことに基づく。

### Rationale

- ShaderをProgram / Uniformの管理に集中させ、GPU Bufferの配置やLifetime差から独立させられる。
- VAOと対応するVBOの構成をRender Resourceで明示し、初期化後のVertex Input Stateを固定できる。
- Static / DynamicでShader Programを共有しながら独立したVAOを利用できる。
- VBO ManagerをVertex Layout非依存のAllocation管理Moduleとして維持できる。
- EBO実装と同時にOwnershipを変更するのではなく、既存機能を維持したRefactoringとして先に実施すれば、回帰確認と問題の切り分けが容易になる。

### Rejected Alternatives

- ShaderがStatic / Dynamic両方のVAOを所有する。Shaderが描画方式だけでなくBuffer管理経路を認識するため採用しない。
- 1つのVAOをVBO切替のたびに再設定する。現行GL33ではAttributeの参照先を再設定する必要があり、初期化後のStateを固定できる複数VAOを選択する。
- VBO ManagerにVAOを所有させる。汎用的なGPU Allocation管理へVertex Layoutや描画Stateの責務を持ち込むため採用しない。
- EBO導入とVAO Ownership変更を一括で実施する。Ownershipのみの変更とIndexed Drawing追加を分ける。

### Consequences

- TODO-080として全5 ShaderへのVAO分離を実施した。各Sliceの現行描画方式とVAO数は維持し、Static / Dynamicの実際の分離はTODO-076へ残す。
- Shader CreateのVBO引数、Shader VAO Bind API、VAOに関するShader Validator等を除去し、Render Resource側へ生成・破棄・設定・BindのOrchestrationを移管した。対応するGPU BufferとBackend ContextのLifetime整合および部分構築失敗時のCleanupもこのOwnership構造に合わせて整理した。
- Vertex Format、GLSL、Geometry Registry、VBO ManagerのAllocation方式、Draw Range、Application向けAPI・既存描画は原則維持する。
- TODO-080完了後にTODO-002でEBO / Indexed Geometryを設計・実装し、その結果を基にTODO-076のText Architectureを再開する。EBOを先行することは全既存MeshへのIndexed Drawing適用を必須にすることではない。
- Shader / VAOの移管はTODO-005のRegistry共有やConfig全面再構成とは別の先行Workである。Resource DomainのDirectory再編やRender Passは行わない。

### Implementation Update — Validation Responsibility（2026-12-02）

VAOのLifecycle OwnerはRender Resourceだが、VAO自身のStorage確保方式および内部表現を管理するModuleはRenderer Backend Concreteである。既存の`validation_policy.md`（Semantic consumption / Semantic ownership / Canonical validation / Ownershipとborrow）に従い、以下の責務分担を実装した。

- `gl33_vao_is_valid()`はNULL、General AllocatorによるVAO管理Object自身のAllocation Validity、`vao_handle`の非ゼロを検査する。Allocation Validityの検査は内部FieldのDereferenceより先に行う。これはGLCE側の管理Objectの整合性検査であり、実GPU Resourceの正常性やOpenGL Operationの成功を保証するものではない。
- `gl33_vao_bind()`は必須引数のNULL検査を維持し、DEBUG / TESTではCanonical Validatorを実行する。成立済みVAOのHandleが0であることは、完全コンストラクタを前提としたInternal Invariantの破損として扱い、`BAD_OPERATION`ではなく`DATA_CORRUPTED`とする。RELEASEでは成立済みInternal Contractを信頼する。`gl33_vao_destroy()`でもDEBUG / TESTのCanonical Validationを実行し、検査失敗時には自身の破棄処理を停止する。
- Renderer BackendのDispatch層は自身のContext / Vtableに関するOperation成立条件を扱い、VAOの内部Semanticを重複検査しない。
- Render ResourceのCanonical Validatorは、所有するVAOの内部ValidityとAllocation Validityの検査を`renderer_backend_vao_is_valid()`経由でBackend Concreteへ委譲する。FrontendからVAOのAllocation方式を仮定した直接検査を除去した。Render Resource自身が所有する構成・Ownership Relationの責務はFrontendに残る。
- 通常のDrawでは対応するRender Resourceが所有するVAOを直接Bindする。対応関係は構築処理・Ownership・変更経路の制限によって成立するInternal Contractとして扱い、Bind対象の正当性を確認するためのFrontend側Canonical Validationを追加しない。

この変更は新しいproject-wide Validation Policyの策定ではなく、既存PolicyをVAOのOwnership変更後の構造へ適用したものである。一般原則の正本は引き続き`validation_policy.md`とする。

### Deferred Work（2026-12-02）

- `gl33_vao_create()`では、現行実装上`mock_glGenVertexArrays()`実行後に生成Handleの非ゼロやOpenGL Operationの成功を確認せずにOutput / SUCCESSを確定している。完全コンストラクタの成功保証をどのように成立させるかは、OpenGL Error Handling Policy、Native APIの成功判定、Result分類、CommitおよびCleanup / Fail-stopの契約に依存する。VAO固有の暫定Policyは設けず、GLEW依存を除去するOpenGL API Layer Refactoring（TODO-079 / `glce_opengl_api_layer_refactoring_work_plan.md`）の中でTODO-007と調整して見直す。
- 現行`void` Destroy APIでは、Canonical Validation失敗をログ出力して自身の破棄を停止できても、`DATA_CORRUPTED`をResultとして上位へ伝播できない。これはVAO固有ではなくEngine全体のDestroy APIとFail-stop Policyの整合に関わるため、独立した後続Workで検討する。Resultを返すAPIへの変更範囲やFATAL伝播の具体方式は本Decisionで確定しない。
- 旧VAO Ownershipや旧Result分類に関するDoxygenの整理は後続作業へ残す。

これらは今回のOwnership / Validation Responsibilityの実装完了とは区別する。OpenGL Error HandlingやEngine全体のDestroy APIの課題が解決済みであることを意味しない。

### Revisit Conditions

- Graphics API / Backend変更によってVertex Input Stateの表現・Binding契約が本質的に変わる場合。
- GPU Bufferの再生成、Streaming、Index Buffer共有等の具体的要件でVAOの構成・Lifetimeを見直す必要が生じた場合。

### Related Decisions / Documents

- 2026-10-19「Renderer Resource LifecycleをResource Manager / Shader / Mesh Renderer / Import Pipelineへ再編する」
- 2026-10-19「VBO ManagerをRenderer Frontendの共通基盤とし、Shader / Resource Managerから引数でBorrowする」
- 2026-10-25「Renderer FrontendをRenderer SubsystemのOwnership Rootとし、Modelの所有をApplication / Sceneへ分離する」
- 2026-12-01「Static / Dynamic Renderingを同一Vertical Slice内の独立したResource管理経路として構成する」
- `design_notes.md` / `glce_todo.md` / `glce_text_rendering_refactoring_candidates.md`
- `validation_policy.md`
- `glce_opengl_api_layer_refactoring_work_plan.md`


---

## Decision: 整数演算基盤をintmathへ集約し、Checked ArithmeticとCaller保証型Arithmeticを区別する

**Status:** Accepted（基盤実装済み。既存手書き演算の置換・回帰確認は継続中）  
**Date:** 2026-12-02  
**Scope:** Base / Integer Arithmetic / Alignment / API Contract / Validation Responsibility

### Decision

整数演算の共通基盤を`intmath.h`へ集約する。`intmath`はC11の`static inline`関数で構成するHeader-only Moduleとし、独立した`.c`、Message出力、Memory Allocation、runtime stateを持たない。Vector / Matrix / 浮動小数点演算および`math_types.h`に依存しない。

`base/choco_math/`というDirectoryを廃止し、`choco_math`、`math_types.h`、`intmath.h`を対応するSource / Include側の`engine/base/`直下へ配置する。数学定数と角度変換Macroは`choco_math.h`に置き、`math_types.h`は型定義を担当する。整数演算のみを必要とするModuleは`intmath.h`を利用する。

整数演算APIは以下の責務に区別する。

| 分類 | 契約 |
|---|---|
| Checked Arithmetic | 表現範囲を検査し、成功時のみOutputを書き換えて`true`を返す。NULL Outputや表現範囲外ではOutputを変更せず`false`を返す。 |
| Checked Conversion | 変換先型の表現範囲を検査し、同じOutput / bool契約を使用する。 |
| Rounding | Callerが事前条件を保証し、APIは検査を行わず演算結果を直接返す。 |
| Predicate | 条件が成立する場合に`true`、不成立または不正な境界値の場合に`false`を返す。 |

Checked Arithmeticは`size_t`、`uint16_t`、`int32_t`、`uintptr_t`について実需要に基づき実装し、Checked Conversionも必要な型間変換だけを提供する。全整数型・全演算の組合せを機械的に整備しない。AddressとSize / Offsetは数値表現が同じ環境でも意味が異なるため、Address用の`uintptr_*`とSize / Offset用の`size_*`を区別する。Address Arithmeticの成功はPointerやAllocationのValidityを保証しない。

`IS_POWER_OF_TWO`は`size_powerof2()`へ統合する。1は2の冪乗として受理し、0は受理しない。`memory_utility`のAlignment処理は`intmath`へ移管し、利用箇所のなかった`memory_utility_padding_calc()`は廃止する。これによって`memory_utility` Module自体を廃止する。

### Rounding APIとCallerの責務

FreeBSDの一般整数向け演算と2の冪乗専用演算を区別する命名を参考に、次のAPIを採用する。Module名はFFmpegの`intmath.h`を参考にしたものであり、両Projectの実装や契約をそのまま移植するものではない。

| API | Callerが保証する事前条件 |
|---|---|
| `size_roundup(value_, alignment_)` | `alignment_ > 0`、切り上げ結果が`size_t`で表現可能（`value_ <= SIZE_MAX - (SIZE_MAX % alignment_)`）。 |
| `size_roundup2(value_, alignment_)` | `alignment_`が0以外の2の冪乗、`value_ <= SIZE_MAX - (alignment_ - 1)`。 |
| `size_rounddown(value_, alignment_)` | `alignment_ > 0`。 |
| `size_rounddown2(value_, alignment_)` | `alignment_`が0以外の2の冪乗。 |
| `size_howmany(value_, divisor_)` | `divisor_ > 0`。 |

全APIが`size_t`を直接返す。API自身は事前条件を検証せず、契約違反時のrecoverable failureを提供しない。事前条件とその成立責任をDoxygenに明記する。任意の正整数への切り上げでは剰余からPaddingを導出し、表現可能な結果に対する不要な中間加算Overflowを避ける。2の冪乗専用の切り上げは加算とBit Maskで行う。`size_howmany()`は商と剰余を使用し、除算前に`divisor_ - 1`を加算する方式を採用しない。

Callerは演算前に必要な条件の成立を保証する。既存のSemantic Validation、Internal Contract、定数、先行演算から成立が導ける場合は、重複検査を追加せず、検査を省略できる根拠を呼び出し箇所の近くへ簡潔に記述する。保証できない条件は明示的に検査し、CallerのOperation Semanticsに応じたResult Codeを設定する。

例えば`linear_range_allocator_allocate()`では、`required_align_`の妥当性を確認した後、`head_offset`が`SIZE_MAX - (required_align_ - 1)`を超えるかを検査してから`size_roundup2()`を実行する。`head_offset`は0を取り得るので、`head_offset - 1`を用いる検査は採用しない。BMP Loaderの行Strideでは、先行する8による切り上げ除算から4 Byte境界への切り上げが表現可能であることを導出できるため、その根拠をコメントに記述し、重複したOverflow Checkを追加しない。

### Context

EBO / Indexed Drawing基盤（TODO-002）の設計では、GPU Buffer上のLogical Byte OffsetをVertex StrideやIndex Sizeの整数倍に整列させる必要がある。Vertex Strideは2の冪乗とは限らず、CPU ObjectのAlignmentと同じ制約をGPU Range管理へ要求することは適切でない。

この契約変更に先立ち、従来の手書きOverflow Checkの置換Task（TODO-019）をInteger Arithmetic基盤の独立Workへ拡張した。CPU / GPU Allocatorの現行Alignment契約はこのWorkでは維持し、GPU側を任意の正整数へ拡張する変更はTODO-002へ分離する。

当初は既存のChecked Arithmeticと同じbool / Output契約を全Rounding APIにも採用し、Alignment不正、NULL Output、OverflowをAPI自身が検査する設計とした。しかし実際のCallerへの適用を進めると、定数や既存のValidationで成立している条件に対してもFailure Pathが必要になった。`size_rounddown2()`のように、妥当なAlignmentが与えられれば結果が表現範囲外にならない演算でも、Callerが発生しないFailureのResult Codeを決める必要が生じた。

また、`size_roundup2()`の`false`がOverflowを意味すると判断するには、AlignmentやOutputの妥当性が成立済みであることをCallerが知る必要があった。Callerで直接条件を検査する方が、検査条件と`OVERFLOW`等のResult Codeとの関係が明確になる場合がある。FreeBSDのRounding MacroとそのCallerで見られる直接的な範囲検査、上流のSemantic Validationによる演算範囲の保証も参考にした。ただしFreeBSD全体が同一方式を採用していると判断したものではない。

Internal Contractを詳細に文章化し、そこからすべての演算の安全性を導出する方式も検討した。しかし仕様変更が頻繁な現段階では、広範なInternal Contract Sectionと実装・Validatorを同期し続けるためのメンテナンスコストが高い。既存のDocumentation方針に従って独立した詳細ブロックを増やさず、安定した公開APIの契約と必要な局所コメントによって意図を残す。体系的な内部仕様の整備はModuleの仕様が成熟した段階で再検討する。

### Rationale

- 整数演算と浮動小数点・Vector / Matrix演算の責務を分離し、不要なHeader依存を減らす。
- Header-onlyの型付き関数により、Macroの多重評価を避け、独立したSource / Build対象を追加せずに小さな演算を提供できる。`static inline`はCompilerによるInliningを保証するものではない。
- CPU Address AlignmentとGPU Logical Offset Alignmentの違いをAPIの契約に反映できる。
- Rounding APIを演算に集中させ、Callerが既に保証した条件を重複検査する必要をなくす。
- 明示的な事前検査では、検査条件に対して直接Result Codeを設定できる。
- Checked Arithmetic / Conversionは、演算と表現範囲の検査を一体化する方が明瞭な箇所で引き続き使用できる。
- 安全性を維持しながら、不要なFailure Path、Validator間の重複、変更頻度の高い内部説明文書を増やさずに済む。

### Rejected Alternatives

- `choco_math`へ整数演算を追加し続ける。整数演算だけを使用するModuleにも浮動小数点・Vector / Matrix関連の依存を残すため採用しない。
- `memory_utility`と`intmath`の双方にAlignment機能を保持する。同種の整数演算責務が分散するため採用しない。
- 全Rounding APIをChecked Arithmeticと同じbool / Output契約にする。実際のCall Siteで不要なFailure PathとResult Code変換が生じたため撤回する。
- Checked版と非Checked版のRounding APIをすべて対で提供する。現時点では具体的な必要性が確認されておらず、APIを増やさない。
- Checked Arithmeticを一律廃止する。演算と検査を一体化する方が適切なOperationも存在するため採用しない。
- 全演算の安全性を詳細なModule Internal Contract Sectionで説明する。仕様変更時の文書同期コストが高く、現在のDocumentation方針とも整合しない。

### Consequences / Implementation Status（2026-12-02）

- `intmath.h`の新設、`base`のDirectory整理、既存Checked Arithmeticの移管、`IS_POWER_OF_TWO` / `memory_utility`の廃止と依存関係整理を実施した。
- Rounding系5 APIをCaller保証型へ変更し、既存`size_roundup2()` Caller全9箇所を移行した。`range_allocator`のPrivate Helper `align_up()`は独自の責務がなくなったため廃止した。
- `ring_queue`のShallow Validatorを`ring_queue_is_valid()`へ統合し、高コストなAllocation Validity検査を`ENABLE_VALID_DEEP`で制御した。これは2026-11-08の既存Decisionの適用であり、新規Validation Architectureではない。
- 次回は`free_list_allocator_status_get()`の`size_rounddown2()`への置換から再開する。その他のAlignment Predicate、`size_howmany()`、Address Arithmetic、Checked Conversion / Arithmeticへの置換と全体回帰確認はTODO-019に残す。
- `validation_policy.md`のChecked / Trusted Preconditionの原則は変更しない。公開APIの事前条件と局所コメントの記述方針は`documentation_guide.md`で扱う。
- TODO-019の完了後にTODO-002へ進む。VBO / EBO共通化、GPU Alignment契約変更、Indexed Drawing、Text Architecture Refactoringは今回完了していない。

### Revisit Conditions

- Roundingの明示的な事前検査が複数Callerで複雑に重複し、Checked版の方が明瞭になる具体的な需要が生じた場合。
- 対象Moduleの仕様が安定し、体系的な内部仕様の維持による利益がメンテナンスコストを上回る場合。
- 新しい整数型、演算、処理系への対応によって現在のAPI集合や実装方式を見直す必要が生じた場合。

### Related Documents

- `intmath.h`
- `documentation_guide.md`
- `validation_policy.md`
- `glce_todo.md` — TODO-019 / TODO-002
- `glce_text_rendering_refactoring_candidates.md` — R-01 / R-02
- 2026-11-08「ValidatorをObject単位に一本化し、ENABLE_VALID_DEEPで検証範囲を制御する」

---

## Decision: GPU AlignmentをLogical Byte Offsetの整列契約とし、Layoutを知るRendererが決定する

**Status:** Accepted（既存Non-indexed経路への実装済み。Indexed Geometry固有の契約・基盤全体の最終回帰確認はTODO-002に残す）  
**Date:** 2026-12-05  
**Scope:** GPU Allocator / GPU Buffer Manager / Alignment / Renderer Config

### Decision

GPU AllocatorのAlignmentはCPU ObjectのAddress Alignmentではなく、GPU Buffer内のLogical Byte Offsetを指定した正整数の倍数に整列させる契約とする。2の冪乗であることを要求しない。CPU AllocatorのAlignment契約は変更しない。

`range_allocator`は生成時の固定`base_align`と各Allocationの`required_align`の一致を要求し、開始Offsetと実確保Sizeをその整数倍とする。`linear_range_allocator`はAllocationごとの任意の正整数`required_align`に開始Offsetを整列させる。要求Size自体を切り上げることは要求しない。両GPU Buffer Managerは固定の`base_align`を各Writeへ適用し、Write Sizeをその整数倍に制約する。一般整数のRoundingには`intmath.h`の`size_roundup()` / `size_rounddown()`等を使用し、Callerが演算前提を保証する。

Application向け`vbo_config_t` / `linear_vbo_config_t`から`base_align`を除去する。Renderer Frontendは各Render ResourceのVertex Layoutを知っているため、内部Manager Configの`base_align`を現行Vertex型の`sizeof()`に設定する。既存Line / Point / UI / Untextured / UI Textの5経路に適用した。EBO用InstanceのAlignmentは将来採用するIndex型のSizeに基づき決定する。

### Context / Rationale

従来の2の冪乗制約はCPU側のAlignmentと同様に扱っていたが、GPU RangeではVertex Strideが12 Byte等の2の冪乗でない値を取り得る。`alignof(vertex_t)`が4であっても、Offsetが4の倍数であることだけではVertex境界を保証できない。Byte OffsetをStrideで除算してDraw Rangeへ変換するには、Strideの整数倍であることが必要である。

ApplicationにAlignmentを選択させると、Vertex LayoutというRenderer内部の知識をApplicationへ要求し、ConfigとLayoutの不整合が起こり得る。内部ManagerはVertex型を知らず、受け取ったAlignmentを保証する。Rendererはその契約に基づきByte OffsetをVertex単位へ変換し、成立済みの整列条件を重複検査しない。これはValidation Policyの変更ではなく、既存のSemantic Ownership / Trusted Contractの適用である。

### Rejected Alternatives

- GPU Alignmentを2の冪乗に固定する。論理Rangeの要求とCPU ObjectのAlignmentを混同するため採用しない。
- Application側に`base_align`を指定させ続ける。Layoutを知るModuleと決定責務が分離してしまう。
- GPU AllocatorにVertex / Index型やOpenGL固有の制約を認識させる。汎用Range管理の責務を超えるため採用しない。

### Consequences / Revisit Conditions

- GPU AllocatorとManagerのAlignment変更、および既存5経路のConfig移行を実施した。R-01 / R-02の既存描画経路への適用は完了。Index型、EBO側Alignment、Indexed Draw RangeはTODO-002の後半で決定する。
- 将来Tightly PackedではないVertex Layoutや別のIndex Representationを採用する場合は、実際のStride / Element Sizeと契約を再評価する。
- 関連: `memory_model.md`、TODO-002、`glce_text_rendering_refactoring_candidates.md` R-01 / R-02、2026-12-02 Integer Arithmetic Decision。

---

## Decision: VBO / EBOのStorage管理をGPU Buffer Managerへ共通化する

**Status:** Accepted（Manager / Backendの汎用化実装済み。EBO利用InstanceとIndexed Drawは未実装）  
**Date:** 2026-12-05  
**Scope:** Renderer Backend / GPU Buffer / Resource Lifetime

### Decision

VBO / EBOは用途の異なるGPU Bufferとして扱う。Storage確保、データ転送、論理Rangeの確保・解放、およびGPU Buffer ObjectのLifecycleは共通のMechanismで提供する。通常の`vbo_manager`を`gpu_buffer_manager`、`linear_vbo_manager`を`linear_gpu_buffer_manager`へ変更する。Backendの`gl33_vbo`、VBO関連型・API・vtableもGPU Bufferへ一般化する。関連Memory Tag、内部Config、API名も用途非依存とする。

通常ManagerはRange Allocatorによる個別Allocation / Free、Linear ManagerはLinear Range Allocatorによる一括Reset / Rollbackを維持する。VBOとEBOは必要な箇所で別Instanceを生成し、それぞれ独立したGPU Buffer Object、Allocator、Capacity、Alignment、Lifetimeを持つ。同一Manager型を利用することはStorageの共有を意味しない。

### Context / Rationale

OpenGLではVBO / EBOはBuffer Objectの利用上の区別であり、Storage管理自体をVertex専用とする必要はない。一方で、Resource LifetimeによるAllocation方式の違いには実需要があるため、通常とLinearのMechanismは統合しない。GPU Allocatorは論理Rangeを管理し、ManagerがGPU BufferとAllocatorを所有する既存のOwnershipを維持する。

### Rejected Alternatives

- EBO用にStorage管理Module一式を複製する。実際に同じMechanismを重複実装することになる。
- 通常 / Linear Managerを単一の汎用Allocation Interfaceへ統合する。異なるLifetimeと操作契約を不必要に隠す。
- VBO / EBOを一つのStorageへ統合することを共通化の条件とする。Resource CapacityとLifetimeの独立性が失われる。

### Consequences / Revisit Conditions

- `renderer_backend_gpu_buffer_t`はBuffer Objectの用途を固定しない。用途はBinding操作で指定する。Manager型名は汎用化し、上位でVBOとして利用する変数名や公開Configの`vbo`はSemantic Roleとして維持する。
- Geometry Registry全体の共有化や全MeshのIndexed化は行わない。Indexed Geometryの表現・EBO Allocation OwnerはTODO-002で設計する。
- 新たなAllocation方式やStorage共有の具体要求が生じた場合に再評価する。
- 関連: `memory_model.md`、TODO-002、2026-11-29 GPU Buffer Allocation Strategy Decision。

---

## Decision: GPU BufferのStorage操作と描画用Bindingを分離する

**Status:** Accepted（既存Non-indexed経路への実装済み。EBOのVAO関連付けは未実装）  
**Date:** 2026-12-05  
**Scope:** Renderer / OpenGL 3.3 / Binding State / Rollback

### Decision

`gpu_buffer_target_t`でBinding用途を指定する。GL33 Concreteは`GPU_BUFFER_TARGET_VERTEX`を`GL_ARRAY_BUFFER`、`GPU_BUFFER_TARGET_INDEX`を`GL_ELEMENT_ARRAY_BUFFER`、`GPU_BUFFER_TARGET_TRANSFER`を`GL_COPY_WRITE_BUFFER`に変換する。`load()` / `subload()`はStorage操作用の`GL_COPY_WRITE_BUFFER`を使用する。

両ManagerのCreate / WriteはTRANSFERへの一時Bind、Storage確保またはUpload、Unbindを内部で完結させる。正常時とRecoverable Failure時のUnbindは同じTargetを用いる。先行Bindingを取得・復元するAutoBindや不要なState Trackingは導入しない。Storage操作用BindingはManagerの操作中に使用し、操作終了時に解除する（Fail-stop対象は通常Cleanupの保証外）。Rollbackは論理Allocationの復元であり、既に転送されたGPU Dataの復元ではない。

Renderer Frontendは描画に必要なTarget、Bindingのタイミング、VAOとVBO / EBOの関係を決定する。Backendは具体的なGraphics API操作を実行する。Managerは上位から指定されたBinding操作を委譲するが、描画StateのPolicyを所有しない。

### Context / Rationale

従来はStorage確保・Uploadにも`GL_ARRAY_BUFFER`を使用していた。EBOの用途で`GL_ELEMENT_ARRAY_BUFFER`を用いて同様の操作を行うと、そのBindingはVAO Stateの一部であるため、Uploadのための一時Bind / UnbindがVAOとの関連を変更し得る。Buffer ObjectとBinding Targetを区別し、VBO / EBO双方のStorage操作にTRANSFERを使用すれば、描画用BindingとVAO Stateへの副作用を分離できる。

VERTEX BindingはAttribute設定に用い、INDEX BindingはVAOとEBOの関連付けに用いる。INDEXをUnbindすると現在のVAOとの関連が解除されるため、EBO実装時はFrontendがその必要性とタイミングを判断する。

### Rejected Alternatives / Consequences

- Buffer Objectに固定Targetを保持させる。Storageと利用用途を不必要に結合する。
- Storage操作に描画用Targetを使用する。VAO StateとStorage管理の独立性を損なう。
- 以前のBindingを問い合わせて自動復元する。既存の責務分離で不要なState取得・追跡・復元を増やす。
- GL33 BackendのGPU Error Handlingの全体的な成功保証は本Decisionでは再設計しない（TODO-007 / TODO-079）。EBOの関連付けとIndexed DrawはTODO-002で実装する。
- 関連: TODO-002、`memory_model.md`、2026-12-01 VAO Ownership Decision。

---

## Decision: GPU Buffer Managerの内部Resourceを公開せず、操作を提供する

**Status:** Accepted / Implemented  
**Date:** 2026-12-05  
**Scope:** Encapsulation / Renderer Core Types / Binding Authority

### Decision / Context

両GPU Buffer Managerは所有する`renderer_backend_gpu_buffer_t`をGetterで公開せず、`bind()` / `unbind()`に`gpu_buffer_target_t`を受け取ってBackendへ委譲する。Renderer Frontendの5種類のVertex Attribute初期化処理はManager経由のBind / Unbindへ移行した。`gpu_buffer_manager_gpu_buffer_get()` / `linear_gpu_buffer_manager_gpu_buffer_get()`は廃止した。

当初はStorage管理と描画用Bindingを分離するため、ManagerのBind / Unbindを廃止し、FrontendがGetterで借用したGPU BufferをBackend APIへ直接渡す案を検討した。しかし、Bindingの決定責務と実行責務は別であり、上位Moduleに内部Resourceを公開する必要はない。Managerに操作を残すことで、上位が内部Objectの表現やLifetimeへ依存する範囲を縮小できる。

`gpu_buffer_target_t`はBackend専用型ではなく、Frontend・Manager・Backendで共有するRenderer-levelの概念となったため、`renderer/core/renderer_types.h`へ移動する。Backend固有のGPU Buffer Object型はBackend側に維持する。

### Rationale / Consequences

- Opaque型の内部Resourceを取得するGetterより、必要なOperationをOpaque型自身が提供する構成を優先する。Getterの全面禁止という共通Policyを追加するものではない。
- FrontendはTargetと操作時期を決定し、VAOを所有・管理する。Managerは内部GPU Bufferの操作実行を担当する。VAO所有やVertex Layout決定をManagerへ移さない。
- Module Boundaryが安定するまで両Managerの`.h` / `.c`のDoxygenを一旦削除した。Documentation管理コストを抑える個別Moduleの暫定措置であり、Project-wideなDocumentation Policyや実装上の契約・Validationを廃止するものではない。
- 将来、操作APIで表現できない具体的なBorrow要求が生じた場合は、その必要性とLifetimeを再評価する。
- 関連: TODO-002、TODO-067、`coding_style.md`、`documentation_guide.md`。

---

## Decision: 現行intmathを維持し、Backend整数型変換の再設計をOpenGL ES対応時へ移管する

**Status:** Accepted（保留方針の決定。Backend Limitsの具体設計は未確定）  
**Date:** 2026-12-05  
**Scope:** Integer Arithmetic / Portability / Renderer Backend Boundary

### Decision

`intmath.h`の現行標準C実装とChecked Arithmetic / Conversionの契約を維持する。C23への移行、GCC / Clang固有Builtinの各Call Siteへの分散、今回のためだけの`size_to_ptrdiff_checked()`追加は行わない。Memory Utility基盤はTODO-081の独立Workとして維持する。

現行GL33 GPU Bufferの`load()` / `subload()`における`size_t`から`GLsizeiptr` / `GLintptr`への直接Castの契約整理はTODO-002からTODO-082へ移管する。当面は既存Castを維持するが、任意の入力について表現可能性が保証されたことを意味しない。新規Indexed Drawingに必要なIndex値域、Offset / Countの表現可能性、Backend制約の検査はTODO-002で扱う。

### Context / Alternatives

`GLsizeiptr` / `GLintptr`を`ptrdiff_t`として扱うChecked Conversion案は、具体的なHeaderのtypedef互換性に依存する。将来のGLEW廃止やOpenGL ES対応を考えると、その型定義を上位Moduleや共通Utilityの前提とすることは避けたい。

GCC / Clangの`__builtin_add_overflow()`やC23の`ckd_add()`を0加算によるChecked Conversionに用いる方法も検討した。変換先整数型に応じた検査ができるが、既存intmathの成功時true・失敗時Output非変更の契約とは異なり、Compiler依存または新しい言語標準の採用も伴う。現段階では現行方式を維持する。

別案として、Concrete初期化時にBackend固有の数値上限をBackend非依存の`size_t`等でOutputし、上位がそのRangeを使って検査する方式を検討した。整数型の表現可能上限とDevice Capability・実Storage確保可能量は別の制約である。Capacityが表現範囲内であり、Allocation OffsetとTransfer SizeがそのCapacity内に収まる契約が成立する場合、重複検査を省略できる可能性がある。ただし現在のBackend API全体でその前提が成立することは確認していない。

### Rationale / Revisit Conditions

単一Backendの段階でLimits型、保持Owner、公開範囲、検査位置、Result分類を固定せず、Desktop OpenGLとOpenGL ESという具体的な比較対象を得てから設計する。TODO-079（GLEW廃止）後のTODO-082で、上限値を通知する案と他の選択肢を比較する。`renderer_backend_limits_t`等は採用済み仕様ではない。

関連: TODO-002 / TODO-007 / TODO-008 / TODO-079 / TODO-081 / TODO-082、2026-12-02 Integer Arithmetic Decision。

### Verification Status

今回の基盤Refactoringは`feature/indexed-drawing`上で段階的に実施し、Source Reviewと開発者による既存Build・描画確認を経てコミットした。2026-12-05の文書更新では`glce_source_context(20261204-203250).txt`の関連Moduleを参照した。基盤全体の最終Clean Build / 全描画経路の回帰 / Failure Injectionは独立に再実施していない。EBO Instanceの導入、Indexed Draw、TextのIndexed化は未実施である。


---

## Decision: Draw RangeとGPU Buffer Allocationの表現を分離する

**Status:** Accepted / Implemented  
**Date:** 2026-12-06  
**Scope:** Renderer Core Types / GPU Buffer Management / Indexed Drawing

### Decision / Context

Renderer Coreの`draw_range_t`はVertex / Index共通の描画範囲を表すValue Typeとし、`size_t first`（開始位置より前の要素数）と`size_t count`（描画対象の要素数）を保持する。単位はByteではなく要素である。旧Vertex専用のRange表現を一般化し、Non-indexed Drawingでも同じ型を使用する。

`draw_range_t`に`limit`、Buffer Capacity、Allocation情報を追加しない。Canonical ValidatorはNULL、Countが0でないこと、`first + count`の表現可能性を検査する。実際のStorageやAllocationの範囲内に収まることは、このValue Type単体のValidityとは別の契約である。

GPU Buffer上の確保情報と描画範囲が必要なModuleでは、`gpu_buffer_range_t`を使用する。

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

描画Rangeへの変換は、対象要素のSizeおよびGPU Buffer ManagerのAlignment契約を知るPipeline側で行う。GPU BufferのAllocation / TransferはByte単位であり、描画Rangeは要素単位とする。Draw Range自体はResourceのOwnerではない。

### Rationale / Consequences

- Vertex RangeとIndex Rangeに別の構造体を設ける必要はない。API引数や保持するModuleが用途を明示する。
- 毎回使用する描画RangeへCapacityやLimitを重複保持させず、そのSemantic Ownerが管理する。
- `draw_range_is_valid()`の成立だけでは、GPU上の実Allocation、Buffer Capacity、Registryとの関係、Index値の妥当性を保証しない。
- Registry・VBO Range・EBO Rangeの相互関係に関するValidationは、後続のValidation Policy適合Workで扱う。

関連: TODO-002、TODO-025〜028（後続Workへの統合対象）、先行のGPU Alignment / GPU Buffer Manager Decision、`memory_model.md`。

---

## Decision: Indexed DrawingはGeometry-local IndexとBase Vertexを使用する

**Status:** Accepted / Implemented  
**Date:** 2026-12-06  
**Scope:** Indexed Geometry / Renderer Backend / GL33

### Decision

GeometryのIndexは、そのGeometryのVertex配列内のLocal Indexとする。共有GPU Buffer上の配置に合わせたGlobal Indexへの書き換えは行わない。GeometryのVertex RangeとIndex Rangeを独立して保持し、BackendにはPrimitive、Index Typeおよび両Rangeを渡す。

GL33 Backendでは`glDrawElementsBaseVertex()`を使用する。対応関係は次の通り。

| Renderer側の情報 | GL33での使用方法 |
| --- | --- |
| `vertex_range.first` | `basevertex` |
| `vertex_range.count` | Geometry側の範囲を表す。GL Drawの直接の引数にはしない |
| `index_range.first` | Index要素Sizeを乗じ、EBO内のByte Offsetへ変換 |
| `index_range.count` | Drawの`count` |
| `index_type_t` | `INDEX_TYPE_U16` / `INDEX_TYPE_U32`を対応するGL Index型へ変換 |

GL33 Backendの`resolve_index()`はIndex TypeとByte Offsetへの変換を担当するPrivate Helperとする。Offset計算にはChecked Multiplicationと`uintptr_t`へのChecked Conversionを使用し、Base VertexとIndex Countは`int32_t`へのChecked Conversionを行う。独立した`base_index`や追加のVertex CountをDraw API引数として渡さない。

Non-indexed Drawingは引き続き`glDrawArrays()`を使用する。Indexed Drawingの導入を理由に全GeometryをIndexed化しない。

### Responsibility / Deferred Work

- Geometry内のLocal IndexとVertexの関係はGeometry側の契約であり、BackendでCPU Index配列の再走査は行わない。
- Renderer内部のRange契約と、OpenGL API固有の引数制約・GPU Error Handlingは区別する。
- 今回追加したChecked Arithmetic / Conversionは維持する。OpenGL API固有の追加制約や実際のGL Errorの検出・Resultへの変換方針は、Semantic OwnerであるOpenGL API側の契約としてTODO-007 / TODO-079で整理する。GL Errorがすべての範囲違反を検出できることを前提としない。
- 既存GPU Bufferの整数型変換契約の見直しは引き続きTODO-082で扱う。

関連: TODO-002、TODO-007、TODO-079、TODO-082。

---

## Decision: EBOとVAOの関連付けはRender Resource初期化時に確立する

**Status:** Accepted / Implemented  
**Date:** 2026-12-06  
**Scope:** Renderer Frontend / Render Resource / VAO State / GPU Buffer Lifetime

### Decision

UI Render ResourceはVBO用とEBO用に独立したGPU Buffer Manager Instanceを所有する。両者はGPU Buffer Object、Allocator、Capacity、AlignmentおよびAllocation管理をそれぞれ持つ。EBOのAlignmentはIndex要素のSizeに基づく。

VAOをBindした状態でEBOを`GPU_BUFFER_TARGET_INDEX`（GL33では`GL_ELEMENT_ARRAY_BUFFER`）へBindし、VAOとの関連付けを確立する。EBOのBindはこの関連付け自体が目的であり、直後にStorage Transferを実行する必要はない。

Indexed Drawでは対象VAOをBindして描画する。関連付け済みのEBOをDrawごとにBindし直す必要はない。VAOがBindされた状態でEBOをUnbindするとそのVAOとの関連が解除されるため、通常の初期化終了処理・描画終了処理としてEBOをUnbindしない。意図的な関連解除が必要な場合のみ、そのVAOのStateを所有する側が操作を決定する。

Storage Create / Write / Rollbackに使用するTRANSFER（GL33では`GL_COPY_WRITE_BUFFER`）は上記の描画用Bindingから独立する。従来通り以前のBindingを取得・自動復元する機構は追加しない。

### Resource Lifecycle / Consequences

UI GeometryのImportではVertex / Indexの両GPU Rangeを管理し、Geometry RegistryのEntryに対応付ける。共有Geometryは既存のRegistryとReference Countの仕組みを使用し、最終Releaseで両RangeとCPU GeometryのLifetimeを終了する。Import途中の失敗については、確保・書き込み済みResourceを追跡してRollbackする既存方針を引き継ぐ。

このDecisionは全Failure Pathの検証完了やValidation Policyへの全面適合を意味しない。Registry Entryと両Buffer Rangeの相互関係の検証、およびFail-stopの適用整理は後続Workとする。

関連: TODO-002、2026-12-01 VAO Ownership Decision、2026-12-05 GPU Buffer Target / Manager Decision。

---

## Decision: Indexed Drawing導入時はUI Meshの固定Quad仕様を維持し、Mesh Architecture再設計を分離する

**Status:** Accepted / Implemented（固定QuadのIndexed Drawing）。Mesh Architecture再設計はDeferred  
**Date:** 2026-12-06  
**Scope:** UI Mesh / Geometry / Material / Texture Atlas / Work Boundary

### Decision / Context

今回のUI Meshは従来通り一つのQuadを描画する。従来の6 VertexによるNon-indexed表現を、4 Vertexと6個の`uint16_t` Local IndexによるIndexed表現に変更する。Import Pipelineで使用するIndex配列は`{ 0, 1, 2, 0, 2, 3 }`である。`ui_mesh_geometry_create_from_indexed_data()`は4 Vertex / 6 Indexの入力契約を維持する。

Geometryの複数保持、任意の頂点数への拡張、Material / TextureのGrouping、Transformの統合は今回のScopeに含めない。一つのMeshが一つのGeometryと描画に必要なMaterial / Texture情報を持ち、Draw単位で既存のModel Matrixを扱う構成を維持する。

### Rationale / Future Work

固定QuadのIndexed化だけではVertexの重複は削減できるものの、Draw Call数の削減や描画性能の改善を保証しない。複数Quadの描画効率を改善するには、Geometryの集合、Material / Textureの共有、座標やModel Matrixの扱いを併せて検討する必要がある。

MaterialをMeshに保持し、一つのMaterialに対応する複数Geometryを扱うMesh構造を候補として検討する。Font Atlasの利用経験を踏まえ、通常TextureへのAtlas導入も候補とする。ただしMaterial Registryの要否、Model MatrixのAuthority、Geometry格納方式、Batchingの具体方式は未決定である。Demo Sceneで必要な描画表現が揃った段階で、実使用要件をもとに判断する。

これらは`glce_mesh_architecture_refactoring_workplan.md`の独立Workへ分離する。TextのIndexed DrawingおよびStatic / Dynamic ArchitectureはTODO-076、Textured MeshはTODO-003で扱う。今回の実装を理由に将来のMesh構造やRegistryの廃止を確定しない。

### Completion / Verification Status

TODO-002のIndexed Drawing実装はここで一区切りとする。文書更新では`glce_source_context(20261205-214243).txt`の関連Moduleを参照した。開発者による現行`test_scene`の正常描画が確認されている。前回までのDecisionにある「EBO未実装」という進捗は、本項の実装完了記録により更新される。

全Build Modeでの最終Clean Build / Link、Scene切替を含む全描画経路の回帰、およびFailure Injectionの最終結果は未確認であり、今回の文書更新で追加実施したものではない。

### Deferred Validation / Documentation

今回のValidation Reviewで判明した横断的な課題はIndexed DrawingのScopeを拡張して修正せず、既存のTODO-025〜028（Canonical Validator Coverage、Validation / Result Classification、Allocator-aware Pointer Validation、DATA_CORRUPTED時のFail-stop）を一つのValidation Policy適合Workへ統合して扱う。個々の課題を削除するのではなく、そのWork内で段階的に整理・検証する。具体的なTask管理は`glce_todo.md`の更新で反映する。

- `ui_mesh_geometry_create_from_indexed_data()`のIndex値の全走査は、現行通りDEBUG / TESTかつ`ENABLE_VALID_DEEP == 1`で実施する。今回のために全Build Modeで実行する変更は行わない。これはProject-wideなValidation Policyの変更ではなく、現行実装を維持する判断である。
- `registry_entry_is_valid()`におけるRegistryとVBO / EBO Rangeの相互関係の検査はTODOコメントを残す。
- Allocation Validity、検証条件、Result Classification、Fail-stop等の横断的問題は上記の統合Workで扱う。
- Doxygen等の整備はTODO-067に残す。

関連: TODO-002、TODO-003、TODO-025〜028、TODO-067、TODO-076、`glce_mesh_architecture_refactoring_workplan.md`、`validation_policy.md`。


---

## Decision: UI Text Renderingは初期化時に生成した共通U16 Index Patternを再利用する

**Update (2026-12-08):** 当時の設計・実装記録を維持する。現行Static / Dynamicの実装状況、CPU Allocationの保留、所有権・API契約は本書末尾の2026-12-08 Decisionsを優先する。

**Status:** Accepted / Not Implemented  
**Date:** 2026-12-07  
**Scope:** TODO-076 / UI Text Rendering / Indexed Drawing / GPU Resource容量・Ownership

### Decision

- UI Textの1 Glyphを4 Vertex（BL / TL / TR / BR）と6個のU16 Local Indexで表現する。色は引き続きMesh単位のUniformで扱う。
- Text専用EBOはRender Resourceの初期化時に最大Glyph容量分の連続したQuad Index Patternを生成し、一度だけUploadする。Glyph番号 `g`（0始まり）に対するIndex列は `4*g + {0, 1, 2, 0, 2, 3}` とする。Mesh境界を初期化時に知る必要はない。
- Static / Dynamic Textは独立したVAO / VBOを保持し、同一のEBOを共有する。EBOそのものではなくEBO ManagerをUI Text Render Resourceが所有し、ManagerがGPU Bufferを所有する。双方のVAOに初期化時に関連付け、DrawごとにEBOをBindし直さない。
- 各MeshのDrawは共通Index Patternの先頭を使用する。 `index_range.first = 0`、`index_range.count = (vertex_range.count / 4) * 6` とし、`vertex_range.first` をBase Vertexとして既存のIndexed Drawを使用する。Vertex Countは正の4の倍数で、参照範囲は割当済みVertex範囲と共通EBO容量内に収まることを保証する。Index RangeはMeshに独立したMemberとして保持しない。既存Backendへは導出したRangeを渡す。
- EBOは初期化完了後に変更せず、MeshごとのIndex生成・Upload・Range Allocation / Release、Frame Reset時のEBO Resetを行わない。Render ResourceのLifetimeに従って解放する。Static VBOの個別Releaseに必要なAllocation情報の保持場所は別途決める。

### Capacity / Config

Application向けText VBO容量はByte SizeではなくGlyph Capacityで指定する方向を採用する。Staticは個別Releaseまで同時に生存する総Glyph数、DynamicはFrame Resetまでに蓄積する総Glyph数の容量であり、1 Drawあたりの最大Glyph数ではない。内部でVertex / Byte容量へ変換する。

最終構成の共通EBOのGlyph CapacityはStatic / DynamicのGlyph Capacityの最大値とし、独立したEBO容量やper-draw容量を追加指定させない。U16固定のため双方のGlyph Capacityの上限は16,384（65,536 Vertex、98,304 Index）とする。これは全U16値をIndexとして用いる固定Triangle Listの上限であり、Backend固有の追加制約は別途確認する。VBO容量は `glyph_capacity * 4 * sizeof(ui_text_vertex_t)`、EBO容量は `max(static_glyph_capacity, dynamic_glyph_capacity) * 6 * sizeof(uint16_t)` としてchecked arithmeticで導出する。

Static側のGPU Buffer Managerが要求する最大同時Allocation数の指定方法、Configの具体的なMember名、Buffer Usage指定、ゼロ容量の扱いは実装対象の契約として決める。EBO Managerの具体型も未確定であり、既存Linear GPU Buffer Managerを初期化時の一括Writeに再利用する案を候補とする。

### Rationale / Alternatives

Non-indexedの6 Vertex方式に対し、4 Vertex方式はGlyphごとのVertex Data量を削減する。個別にIndexを生成・格納する方式は通常のIndexed Geometryとの形式的統一に利点があるが、固定Quad TopologyのTextでは同じIndex列を重複して保存・転送し、二つのRangeを管理することになる。

VBO全体の絶対Vertex位置をIndex値に対応させてEBO内の読み出し位置を切り替える方式も成立するが、既存のGeometry-local Index / Base Vertex契約に従うことで、すべてのMeshがEBOの先頭部分を再利用できる。EBOはStatic / Dynamicの合計容量を必要としない。U32固定や容量に応じた型選択、別のper-draw上限を用いたEBO縮小は現時点の要件では採用しない。EBO共有はUI Text Slice固有であり、通常UI MeshのGeometry / Index管理を変更しない。

### Implementation / Remaining Design

Static側のConfig変更から着手し、Static描画経路を先に整備する。Dynamic側の既存Config / Non-indexed経路はその段階では維持し、Static側成立後に移行する。最終的な共通EBO容量契約は両経路の移行完了時に成立させる。

D-02〜D-05の具体設計は全項目を先行確定するのではなく、対象Moduleの実装に合わせて議論・決定する。D-06は設計判断と実装・検証の整合を段階的に整理する。Static Mesh / Registry、CPU Allocator / Geometry / Generator / Pipeline、Frontend API、GPU同期、Font Atlas、Render Packet等は未決定のままとする。

初期化時の部分失敗、EBOとVAOの解放順序、Static / DynamicのVBO Range / Font利用権のRollback、Fail-stop、Count / Capacity境界の具体的な検査は関連実装で確認する。本Decisionは設計合意の記録であり、Source変更、Build、描画、Failure Injectionの完了を意味しない。

関連: TODO-076、`font_text_rendering_spec.md`、`glce_text_rendering_refactoring_workplan.md`、2026-12-01 Static / Dynamic Rendering Decision、2026-12-06 Indexed Drawing / EBOとVAOの関連付けDecision。


---

## Decision: Text共通EBOをLinear GPU Buffer Managerで初期化し、Dynamic Indexed Drawingを先行する

**Update (2026-12-08):** 当時の設計・実装記録を維持する。現行Static / Dynamicの実装状況、CPU Allocationの保留、所有権・API契約は本書末尾の2026-12-08 Decisionsを優先する。

**Status:** Accepted / Common GPU Resources and Dynamic Indexed Drawing Implemented  
**Date:** 2026-12-07  
**Scope:** TODO-076 / UI Text Rendering / GPU Resource Initialization

### Decision / Supersession

直前の共通U16 Index Pattern DecisionのTopology、Glyph Capacity、Base Vertex、Ownership、EBO共有と初期化後不変の契約は維持する。一括UploadとStatic先行の実装順のみを変更し、過去Decisionを履歴として残す。

- 既存Linear GPU Buffer Managerを共通EBOのOwnerとして使用し、Glyphごとに6個のU16 Index（12 Byte）のStack配列を生成、順次Writeする。初期化完了後にWrite / Resetしない制約はText Render Resourceが担い、汎用Linear ManagerのContractは変更しない。
- Static VBOは通常GPU Buffer Manager / BUFFER_USAGE_STATIC、Dynamic VBOはLinear GPU Buffer Manager / BUFFER_USAGE_DYNAMIC、共通EBOはBUFFER_USAGE_STATIC。両VAOへ同じEBOを初期化時に関連付け、破棄時はVAOをManagerより先に破棄する。
- Application Configは`static_glyph_capacity = 1024`、`dynamic_glyph_capacity = 1024`、`static_max_allocation_count = 512`、`max_font_count = 8`。公開`ui_text_mesh_resource_config_is_valid()`は非NULL、両Glyph Capacityが1〜16,384、Static最大同時Allocation数が正、Font数が1〜UINT16_MAXであることを検査する。ゼロ容量（経路の無効化）は現行契約では認めない。
- 共通基盤を先に作成し、既存Dynamic描画の4 Vertex生成、U16 Indexed Drawへ移行する。その後、Static Meshの型・Allocation情報・Font利用権・Import / Release / Drawを整備する。現行test_sceneの描画はまだDynamicである。

### Rationale / Alternatives

全EBO容量分のIndex列をGeneral Allocatorから一時確保する方式は、最大Glyph容量に応じてCPU一時Memoryが増える。Linear ManagerとGlyph単位の逐次Writeにより一時Memoryを固定化でき、個別Range管理のNode Poolも不要となる。初期化時のWrite呼出回数は増えるため、必要性が計測で確認されれば固定サイズChunk方式を再評価する。EBOそのものは描画間・Frame間で更新しない。

共通Resourceを先に作り、現在動いているDynamic描画からIndexed Drawingを適用することで、Static MeshのLifetime・Registry等の未決定事項とIndex方式の実装を分離できる。Static先行を維持するためだけに暫定Resource契約を作らない。

### Consequences / Remaining Work

Static GPU Resourceは基盤のみ実装済み。Static Meshの個別Release・Font利用権・Registry、CPU Geometry / Allocatorの分離、明示的なDynamic経路とFrontend APIの整理、GPU同期、Font Atlas、Render Packetは後続設計とする。

---

## Decision: GPU Buffer ManagerはLogical Byte Rangeの包含判定APIを提供する

**Update (2026-12-08):** 当時の設計・実装記録を維持する。現行Static / Dynamicの実装状況、CPU Allocationの保留、所有権・API契約は本書末尾の2026-12-08 Decisionsを優先する。

**Status:** Accepted / Implemented  
**Date:** 2026-12-07  
**Scope:** GPU Buffer Manager / Linear GPU Buffer Manager / Text Draw Validation

### Decision

両GPU Buffer Managerの`*_is_in_range(manager, offset, size)`はByte単位のLogical Capacityに対する包含判定であり、NULL・size=0・容量外をfalseとする。加算Overflowを避けるためOffsetを先に検査し、残容量との比較で判定する。Allocation済み領域・Alignment・Lifetime・Reset後の有効性・GPU実体照会・Canonical Validationを保証するAPIではない。

Text DrawはVertex Countが正の4の倍数であること、Vertex RangeのByte変換・Index Count導出がchecked arithmeticで成立すること、Dynamic VBOのLogical Rangeに収まることを検査する。共通EBOは両VBOのGlyph Capacityの最大値に基づく完全なIndex Patternとして初期化されるため、上記の範囲契約を満たすDrawではEBOの先頭から必要なIndex Countが収まる。EBO容量の独立照会は要求しない。実際のVertex Dataが利用可能かどうかはAllocation / Lifetime契約の責務として区別する。

### Rationale / Consequences

CallerにManager内部CapacityやGPU Bufferを公開してByte Range判定を重複実装させない。Storageを所有するManagerが自身のLogical Capacityを用いて判定し、Vertex / Glyph / Indexなどの描画固有の意味はFrontend側に残す。is_in_rangeをAllocation ValidityやModule全体のValidatorの代替としない。

### Verification Status

2026-12-07の最新Source（`glce_source_context(20261207-002934).txt`）を照合。変更対象CファイルのC11構文検査はDEBUG / TEST / RELEASE × ENABLE_VALID_DEEP 0 / 1で成功し、両GPU Buffer Managerのis_in_rangeはUBSan付きの境界テスト（各291,785組の小容量・Offset・Sizeの組合せ、NULL・SIZE_MAX境界も確認）で成功した。全体Clean Build / Link、実機描画・通常Mesh回帰、Failure Injection、Commit / Merge結果は未確認。

関連: TODO-076、`font_text_rendering_spec.md`、`glce_text_rendering_refactoring_workplan.md`、直前の共通U16 Index Pattern Decision、GPU Buffer Manager内部Resource非公開Decision。

---

## Decision: UI Textの基本描画経路を先行実装し、最終Mesh Architectureは上位の利用要求に基づいて決定する

**Status:** Accepted / Basic Rendering Implemented / Remaining Architecture Deferred  
**Date:** 2026-12-08  
**Scope:** TODO-076 / TODO-003 / TODO-084

### Decision / Rationale

- 現段階ではStatic / Dynamic Textの基本描画を成立させる。Scene / Panel等の実際の利用要求が具体化する前にGeometry / Mesh / Registry / Pipelineの最終構造を固定しない。
- Textでは重複Resourceの排除によるGeometry Registryのメリットは比較的小さいと考えられる。一方IDの発行・再利用、参照サイズ等のメリットは残る。これはRegistry全体の廃止を決定するものではない。
- 固定ラベル・選択変更時の説明文等はScene / Panelの管理、FPS・Object情報等はScene State / Eventに基づく生成を候補とする。GeometryへのPointer参照、共通Mesh型、PanelからRender PacketへのPushは将来の候補であり採用済み仕様ではない。
- 全基本Mesh種別を揃えるため次はTextured Mesh（TODO-003）を優先する。専用UI Text Scene（TODO-077）、旧test_sceneの暫定処理削除（TODO-078）、残Refactoringは後続に残す。Textured Mesh以降の順序は別途決定する。

基本実装前の過度な設計による手戻りを避け、上位の実需要で下位の契約を洗練する。下位レイヤーの全仕様・検証が終了したという意味ではない。

---

## Decision: Static / Dynamic UI Text Meshの暫定公開型とGPU Range・Font利用権の管理

**Status:** Accepted / Implemented（暫定構造）  
**Date:** 2026-12-08  
**Scope:** UI Text Mesh / Frontend / Resource Lifetime

- 既存 `ui_text_mesh.h` に公開 `static_ui_text_mesh_t`（`gpu_buffer_range_t range` / Font ID / Color）と `dynamic_ui_text_mesh_t`（`draw_range_t range` / Font ID / Color）を定義する。現段階ではGeometry Registryを導入せず、CPU Geometry・文字列・独立Index RangeをMeshに保持しない。
- Static ImportはGPU Buffer ManagerのWrite成功時に返るAllocation Descriptorを保持し、Offset / Vertex StrideからDraw Rangeを導出する。Static ReleaseはDescriptorを用いて個別freeする。Dynamic ImportはLinear GPU Buffer ManagerのOffsetからDraw Rangeを導出し、Frame境界のResetで無効化する。
- Static / Dynamic専用Import / Draw、Static専用Release、共通Font Import / Release・Render Update、Dynamic VBOのみをResetする既存 `renderer_frontend_dynamic_ui_text_mesh_vbo_reset()` を利用する。Shared EBOは初期化後不変。
- Scene等の上位OwnerがStatic Rangeの利用Lifetimeを管理し、Release済みMeshをDraw / Releaseしない。Release APIはconstのまま維持しMeshを初期化しない。生存中MeshをImport出力先として上書きしない。Valueのコピーは新たな利用権を発行しない。
- Font利用権はMesh Import / Releaseとは独立し、上位OwnerがFont Importから最後のDrawまで保持し、Mesh Release後にFont Releaseする。
- Drawは正の4の倍数のVertex Count、checked Byte変換、対応VBO ManagerのLogical Capacity内のRange、checked Index Countを検査する。共通EBOの容量契約を利用し独立照会しない。包含判定はAllocationの生存性・Ownerを証明しない。

Mesh Validatorは他Meshと一体で後続整備する（TODO-025、Text WorkPlan）。StaticのDraw RangeとAllocation InfoのByte Offset / Sizeの一致はMesh単体の検査候補。Font ID、VBO Capacity、Allocationの利用権等は関連Resource Owner側の検査と区別する。

### Verification Status

最新Source `glce_source_context(20261207-215655).txt` を照合。直前の `glce_source_context(20261207-213215).txt` の変更対象2 Cファイル（renderer_frontend.c / test_scene.c）は GCC C11構文・型検査で DEBUG / TEST / RELEASE × ENABLE_VALID_DEEP 0 / 1 の全6組合せに成功。最新SnapshotではApplicationの実測Delta Time・Frame Rate Limitとtest_sceneのFPS表示が追加された。開発者からStatic / Dynamic混在描画とFPS表示の正常動作報告（56.5 FPS）がある。最新Snapshot全体のClean Build / Link、全Mode実機、複数Static Allocationの非ゼロBase Vertex描画・領域再利用、Scene切替、Failure Injection、Commit / Merge結果は未確認。

---

## Decision: TextのCPU一時GeometryはGeneral Allocatorを維持し、Dynamic TextへのFrame Allocator導入を延期する

**Status:** Accepted / Current Implementation Maintained / Optimization Deferred  
**Date:** 2026-12-08  
**Scope:** CPU temporary Storage / TODO-076

両経路は共通の `ui_text_mesh_geometry_t` とVertex ArrayをGeneral Allocatorから取得し、同期的Upload完了後にDestroyする。CPU一時StorageとGPU RangeのLifetimeは独立する。

Frame Allocatorは既にRender Packetで使用されているが、現行GeometryのDestroy / ValidatorはGeneral Allocatorの個別Allocationを前提とする。単純なAllocator置換では契約が成立しない。GeneratorとStorage Ownershipの分離、caller-owned Vertex Array、専用AllocatorまたはScratch再利用を候補とし、具体Owner / Capacity / Reset Timing / Failure Recovery / Validatorは後続Workで決定する。既存Allocatorの仕様変更やCPU Allocation経路の分離は今回行わない。

---

## Decision: 実測Delta Timeと60 FPS目標の暫定Frame Rate LimitをApplicationに置く

**Status:** Implemented / Temporary  
**Date:** 2026-12-08  
**Scope:** Application / test_scene / TODO-035 / TODO-085

`application_run()` がPOSIX CLOCK_MONOTONICでFrame開始間隔を計測し、初回は0、以後実測秒をScene Updateに渡す。Buffer Swap後の経過時間との差分が正ならnanosleepする（目標60 FPS）。OS scheduling・描画時間により厳密な60 FPSは保証しない。test_sceneは8x16の固定Static Textと12x24のDynamic Frame Time / FPS表示を共存させる。標準C snprintfで文字列化し、0秒時は未計測表示とする。時刻APIのPlatform移管、VSync、Frame Pacing、平均値・表示更新頻度等は独立した後続Taskとする。

---

## Decision: RegistryのOwnershipをRender ResourceからRenderer Frontend直下へ移す

**Status:** Accepted / Implementation in Progress（全Registryの移行完了・検証完了は未確認）  
**Date:** 2026-12-09  
**Scope:** Renderer Frontend / Registry / TODO-003 / TODO-005

### Context

Textured Meshの導入に際し、Default Textureの生成と登録を検討した。Texture RegistryをUI Mesh固有のRender Resourceが所有する従来構造では、Textured Meshから同じRegistryを利用するためにUI Mesh側の所有構造へ依存することになる。

この具体的な要求を契機に、2026-11-24に保留したRenderer Resource Ownershipの再構成のうち、Renderer Frontend内部の直接Ownerの変更を先行することとした。

### Decision

全RegistryをRenderer Frontendの直接Owned Resourceとする。複数Render Resourceから利用するRegistryだけでなく、現時点で特定Meshの描画経路からのみ利用するRegistryも対象とする。

現行の対象はLine / Point / UI / Untextured Mesh Geometry Registry、Texture Registry、Phong Material Registry、Font Registryの7種である。今後追加するTextured Mesh Geometry Registryも同じ原則に従う。

Registryの生成・終了処理を個々のRender ResourceのLifecycleから分離し、Renderer FrontendのCreate / Deinitializeおよび部分構築時のRollbackで管理する。必要に応じてprivate helperへ処理を分割してよいが、個々のRender ResourceをRegistryのOwnerとしない。

### Rationale

Registryの責務は登録ResourceのIdentity、Lifetime、Reference Right等の管理であり、特定Shaderによる描画ではない。現在のConsumer数によって直接Ownerを決めると、利用範囲が変化するたびにOwnershipを再構成する必要が生じる。

RegistryをFrontend直下へ配置することで、Texture / Phong Material等を複数描画経路から利用可能にしつつ、Geometry Registryの型や既存Vertical SliceのSemantic Boundaryを維持できる。登録ResourceそのもののOwnerは引き続き各Registryであり、Frontendが個々の登録Resourceを直接所有することを意味しない。

### Consequences / Supersession

- Registryの直接OwnerとRegistry InstanceのSharing Policyを別々に決定する。Texture / Phong MaterialはTextured Meshとの共用を想定するが、全Geometry Registryを統合することは要求しない。
- Registryの存廃、型・実装の統合、Resource DomainのSystemsからの独立化は後続Workで検討する。
- 2026-11-24のOwnership再構成保留Decisionのうち、Frontend内部のRegistry直接Owner変更に関する保留を解除する。それ以外の再評価条件は維持する。

---

## Decision: GPU Buffer ManagerのOwnershipをRender ResourceからRenderer Frontend直下へ移す

**Status:** Accepted / Implementation Pending（完了未確認）  
**Date:** 2026-12-09  
**Scope:** Renderer Frontend / GPU Buffer Manager / Render Resource / TODO-005

### Decision

通常GPU Buffer ManagerとLinear GPU Buffer Managerを含む全GPU Buffer ManagerをRenderer Frontendの直接Owned Resourceとする。現行の対象はLine VBO、Static / Dynamic Point VBO、UI VBO / EBO、Untextured VBO、Static / Dynamic UI Text VBO、UI Text共通EBOの9 Instanceである。

Render ResourceはShaderとVAOを直接所有し、描画構成を管理する。GPU Buffer Managerが所有するGPU Bufferを描画構成から利用するが、Render ResourceはManagerを所有しない。Shader ProgramのOwnerは引き続きShader Moduleである。

### Rationale

GPU BufferはVertex / Index DataのStorageであり、特定ShaderやVAOに固有のResourceではない。OpenGLではVAOとVBOの一対一対応は要求されず、複数VAOが同じVBOを参照することも、単一VAOのAttributeが複数VBOを参照することも可能である。

Static / DynamicでAllocation PolicyやReset Timingが異なることも、直接Ownerを変える理由にはならない。Dynamic PointやDynamic TextだけをRender Resource所有に残す構造は採用しない。

### Consequences

- 今回は既存Manager Instance、Capacity、Allocation Policy、Buffer Usage、Reset Timing、Draw Range契約を維持する。Buffer Instanceの統合は行わない。
- VAOの構築に必要なBufferを先に利用可能にし、破棄・Rollbackでは依存ResourceのLifetimeを維持する。VAOを対応するManagerより先に破棄する。RegistryがGPU Rangeを管理する場合もManagerのLifetimeとの整合を確保する。具体的な処理順は実装時に確認する。
- UI Text共通EBOは従来通りStatic / Dynamic双方で利用し、初期化後にWrite / Resetしない。過去のDecisionにおけるRender ResourceのEBO Manager直接所有という記述のみを更新し、Index Pattern等の契約は維持する。
- 2026-12-01のShader / VAO Ownership分離Decisionを維持する。

---

## Decision: GPU StorageのSharing PolicyをOwnershipおよびAllocation Policyから独立させる

**Status:** Accepted / Architectural Principle（新規Buffer共有の実装は対象外）  
**Date:** 2026-12-09  
**Scope:** GPU Storage / VBO / EBO / Mesh Architecture

### Decision / Rationale

GPU StorageのOwnership、Sharing Policy、Allocation Policy、格納DataのLifetime、Vertex Format、Geometry Semanticを独立した設計軸として扱う。

Dedicated / SharedはStorage固有の性質ではなく、具体的な利用要求に基づく利用形態である。Static / Dynamicの違いやVertex Formatの違いだけで、Architecture上のSharingを禁止しない。

例えば、単一VBOにStatic領域とDynamic領域を設け、前者をFree List、後者をLinear Allocationで管理する構成は概念上成立する。異なるVertex Formatを同一Storageに格納する構成も、Byte Offset、Stride、Alignment、VAO設定、Draw契約が成立するなら候補となる。

ただし、これは現行Manager APIでそのまま実現できるという意味ではない。実際のSharingはStorage Layout、領域管理、Capacity、Lifetime、GPU同期、更新コスト、性能等を具体的な要求に照らして決定する。

### Consequences

今回の直接Owner変更と、将来のGPU Buffer Instance統合を区別する。具体的な利用要求がない段階で共用Buffer用のAllocatorや汎用Storage管理機構を追加しない。既存Static / Dynamic描画の独立したAllocation経路は維持する。

---

## Decision: Default Textureの生成統括と登録ResourceのOwnershipを分離する

**Status:** Accepted / Implementation Pending  
**Date:** 2026-12-09  
**Scope:** TODO-003 / Texture Registry / Texture Pipeline / Renderer Frontend

### Context / Considered Alternatives

当初はTexture RegistryのCreate時にDefault Textureを自動生成する方式を検討した。この方式ではRegistryの初期化完了時にDefault Textureの存在を保証できる。一方、GPU Textureの生成にはRenderer Backend Contextが必要であり、Registryに生成処理のためのBackend依存を追加する必要が生じる。

### Decision / Rationale

Texture Registry自身はDefault Textureを生成しない。Renderer FrontendがResource生成を統括し、生成したCPU / GPU ResourceをTexture Registryへ登録する。具体的な生成処理は既存Pipeline等の再利用可能性を確認して決定する。

Registryは登録されたResourceの管理を担う。生成とOwnership Commitを分離することで、Registry CreateにGPU Resource生成用のBackend Context依存を持ち込まない。登録後のDefault TextureのLifetimeはTexture Registryが管理する。

### Consequences

- Default Textureの存在保証はTexture Registry単体のCreate完了時ではなく、必要なDefault Textureを登録したRenderer Frontendの初期化完了時に確立する。
- Defaultは1×1 RGB8とし、Diffuse / Specularは白（255,255,255）、Normalは（128,128,255）とする。用途別の予約Resource Name、Registry発行ID、通常Reference Countの対象外とする方針を維持する。未指定MapとImport失敗を区別し、失敗時の暗黙Fallbackは行わない。
- 予約名称の具体契約、Slot / Capacity、取得API、登録・解放時の識別、生成失敗時のRollback、既存Solid Color Pipelineの利用可否は実装前に確認する。
- Texture ObjectとTexture Unit Bindingの全面分離は今回のOwner変更とは別の課題とする。

---

## Decision: Renderer Frontend ConfigをResource管理の責務に基づいて再構成する

**Status:** Accepted / Implementation Pending（具体型・名称は実装時に確定）  
**Date:** 2026-12-09  
**Scope:** Renderer Frontend Config / Registry / GPU Buffer Manager / TODO-005

### Decision / Rationale

Registry CapacityとGPU BufferのCapacity / Allocation関連Configを、個々のMeshのRender Resource Configから分離し、Renderer Frontendが管理するResourceのConfigとして扱う。

対象はVBOだけでなくEBO、Static / Dynamic Point Capacity、Static / Dynamic Glyph Capacity、最大同時Allocation数等を含む。Applicationが指定するResource Budgetと、Engineが構成するShader / VAOを区別する。

従来のMesh別Render Resource Configに設定項目が残らない場合は、空のConfig型を維持する必要はない。Configの具体的な型分割、Member名、ValidatorおよびApplication側の初期化方法は実装時に確定する。既存Capacityの意味や制約をOwnership変更だけを理由に変更しない。

### Consequences

Config、Create / Deinitialize、Rollback、Validator、Import / Release / Drawで参照するOwnerを整合させる。既存のResource管理に必要な設定を失わないようにする。Shader / VAO固有の新しい設定が必要になった場合は、その要求に応じて検討する。

---

## Decision: Renderer Frontendのモジュール分割ではDomain Internal Headerを使用する

**Status:** Accepted / Module Split Deferred  
**Date:** 2026-12-09  
**Scope:** Renderer Frontend / Module Boundary / Encapsulation

### Context / Alternatives

肥大化したRenderer FrontendをMeshごとの実装Moduleへ分割する予定がある。RegistryとGPU Buffer ManagerをFrontend直下へ移すと、各Render Resourceだけを移動しても必要なResource参照が完結しない。

必要Resourceを個別の引数で渡す方式やMesh固有の非所有Context構造体を導入する方式も検討した。後者ではPointerの重複保持やContextのLifetime・Validation管理が必要になる可能性がある。

### Decision / Rationale

Renderer Frontend Domain全体を内部実装のEncapsulation単位とする。将来のモジュール分割時にはFrontendの内部構造をInternal Headerに定義し、そのIncludeをRenderer Frontend Domain内のModuleに限定する。

公開Headerでは引き続き`renderer_frontend_t`をOpaque Typeとし、Application / SceneおよびDomain外部のModuleへ内部構造を公開しない。Mesh固有Context構造体は導入しない。

今回の分割の目的はFrontendの肥大化解消であり、各Meshの描画実装を独立した再利用可能Subsystemにすることではない。Domain内部で共通の内部構造を参照できることを許容し、不要な中間構造や引数の受け渡しを増やさない。

### Consequences

Internal HeaderのInclude範囲はArchitecture上の規約とする。CのHeader自体がDomain外からのIncludeを自動的に禁止するわけではない。具体的なファイル名・Directory構成・共通Helperの公開範囲はモジュール分割時に決定する。今回のOwnership移行にモジュール分割そのものは含めない。

---

## Decision: Renderer FrontendのResource Ownership移管とConfig再構成の実装確定

**Status:** Accepted / Implemented（Ownership / Configの対象Scope）  
**Date:** 2026-12-10  
**Scope:** Renderer Frontend / TODO-003 / TODO-005 / TODO-084

### Context

2026-12-09のResource Registry、GPU Buffer ManagerのOwnership移管およびConfig再構成に関するDecisionを実装へ反映した。本Decisionはそれらの設計方針を置き換えるものではなく、実装過程で確定した具体構造と判断理由を補足する。

### Decision / Rationale

Renderer Frontendが`resource_registries_t`と`gpu_buffer_managers_t`を直接所有する。前者はGeometry Registry 4種、Texture / Phong Material / Font Registryの計7種、後者はVBO用7 InstanceとEBO用2 Instanceの計9 Managerを集約する。Mesh別Render ResourceはShaderとVAOを管理し、RegistryやBuffer Managerを所有しない。集約はOwnershipの明確化を目的とし、Manager InstanceやRegistry Instanceの統合を意味しない。

Application向け`renderer_frontend_config_t`は`renderer_registry_config_t registry_config`と`renderer_gpu_buffer_config_t gpu_buffer_config`で構成する。従来のMesh別`xxx_mesh_resource_config_t`は廃止する。Registryの登録CapacityとGPU BufferのStorage Budgetは異なるsemanticを持つため、独立したConfigとして指定する。

GPU Buffer ConfigではByte Sizeではなく、Line数、Point数、UI Geometry数、Untextured Vertex数、Glyph数という利用上の論理Capacityを指定する。Vertex / Index Format、要素数、Alignment、Buffer Usageを知るRenderer Frontendが内部Manager Configを構築する。Byte Sizeの算出にはchecked arithmeticを使用する。UI Geometryは4 Vertex / 6 Index、Text Glyphも4 Vertex / 6 Indexとし、Shared Text EBOはStatic / Dynamic Glyph Capacityの大きい方に対応する。U16 IndexによるGlyph Capacityの上限16384は維持する。

最大同時Allocation数はRegistry Capacityや論理Capacityから自動算出せず、明示的なConfigとして維持する。Registry Entry数、格納可能な要素数、同時に生存するAllocation数は別の制約であり、特定の対応関係をConfigの一般契約に持ち込まない。

### Resource生成とRollback責務

- `resource_registries_create()`は空RegistryのCPU storageをSubsystem Allocatorから取得する。生成途中のRecoverable Failureに対するSubsystem AllocatorのRollbackは上位の`renderer_frontend_create()`に委譲する。
- `gpu_buffer_managers_create()`はGPU BufferおよびGPU Allocator等を生成するため、Subsystem AllocatorのRollbackだけでは取得済みResourceを解放できない。Recoverable Failureでは同Helperが生成済みManagerを`gpu_buffer_managers_deinitialize()`で破棄する。成功後のLifetime管理と後続初期化失敗時の破棄はRenderer Frontendが担う。
- Render ResourceのCreateには生成済みManagerを渡し、VAOをそのManagerのBufferに関連付ける。Render Resource内部で別のManagerを生成しない。Geometry Importが書き込むBufferとVAOが参照するBufferを一致させる必要がある。Line Meshの移管途中では両者が別Instanceとなり、API Errorなしに描画されなくなる問題が発生した。この問題を契機に生成責務とVAO関連付けの整合性を確認した。
- 通常のDeinitializeではRegistryが管理するRangeの解放およびVAOの破棄をManagerの破棄より先に行い、Backend Contextは最後まで維持する。DATA_CORRUPTED確定後の扱いは既存Validation Policyに従う。

### Validation責務

FrontendのCanonical Validatorは集約構造を経由して各Registry / ManagerのValidatorを呼び出す。Child Object自身のAllocation ValidityはそのChildのsemantic ownerへ委譲し、FrontendがChildの内部Allocation方式を前提として直接検査しない。この判断は既存Validation Policyの適用であり、新しいProject-wide Validation規則を追加するものではない。

### Consequences / Remaining Scope

既存のStatic / Dynamic Allocation Policy、Shared Text EBOの初期化後不変契約、Meshの利用Lifetimeを維持する。実際のBuffer共用化、Registryの存廃、Mesh型統合、Frontendのモジュール分割、Default Textureの生成・登録は後続Workとする。GPU Buffer使用量取得APIとApplication Diagnosticsへの表示も別の後続作業として扱う（2026-12-11に完了。後続Decisionを参照）。

### Verification Status

実装差分`diff(1).txt`および`diff(4).txt`に基づく記録。Ownership / Config移管の実装状態と包括的な回帰検証の完了状態は区別する。本Decisionの追記時に新たなBuild / 実機試験 / Failure Injectionは実施していない。

---

## Decision: GPU Buffer DiagnosticsをRenderer FrontendのSemantic Boundaryに閉じ込める

**Status:** Accepted / Implemented（Runtime Statusの対象Scope）  
**Date:** 2026-12-11  
**Scope:** TODO-003 / GPU Allocators / GPU Buffer Managers / Renderer Frontend / Application Diagnostics

### Context

Renderer FrontendのOwnership / Config再構成により全9 GPU Buffer ManagerがFrontend直下のOwned Resourceとなり、GPU Buffer CapacityをLine、Point、UI Geometry、Vertex、Glyph等の論理単位で指定できる構造が成立した。設定した容量と実際の占有量を実行時に比較できるようにするため、GPU AllocatorからApplicationまでのRuntime Status取得・表示を整備した。

### Decision / Rationale

- GPU Allocatorは論理Byte Rangeの占有量・空き領域等を提供し、GPU Buffer Managerは下位Statusと自身のConfigを組み合わせる。いずれもMesh / GeometryのSemanticを持たない。
- Renderer Frontendは所有するManagerの状態を集約し、自身が容量生成時に用いる描画要素の定義に従ってByte量をElement数へ換算し、Renderer固有のReportを整形・表示する。Applicationは個別Manager・Allocatorの内部型や描画要素換算へ依存しない。
- 上位でGPU Statusの個別値を消費する要求は現時点でないため、Frontend固有のRange / Linear Status型と集約構造体はrenderer_frontend.c内のprivate型とする。共通Fieldのためだけの追加構造体や公開集約Getterを作らない。Frontendは表示API renderer_frontend_gpu_buffer_status_print() を公開する。
- 集約Snapshotをrenderer_frontend_tに永続保持し、表示API呼び出し時に更新する。大きな集約Snapshotを一時的にStackへ確保しない。Snapshotは描画・Allocationの管理状態を構成しないためCanonical Validationの対象外とする。
- GPU Allocator / Managerのstatus_get()は正常な生存Objectを前提とするvoid APIとし、NULLの場合は何も行わず、Canonical Validatorを起動しない。StatusはValidityを表さない。Range StatusはFREE Range走査を行うためO(n)、Linear StatusはO(1)。値の意味はmemory_model.md §8に記録する。破損時の明示的Validation Reportは別責務とする。
- Application Diagnosticsは診断要求の解釈、CPU Memory Report、Renderer固有Reportの呼び出しと全体の統合を担当する。起動時・KEY_1でRuntime Status、終了時はRenderer解体後にCPU Memory Statusのみを表示する。
- Status ReportとLoggingは分離する。Reportはstdoutへのfprintf()による明示的な表示とし、Build ModeによってINFO_MESSAGE()が無効になる場合でもCPU / GPU Statusを表示できるようにする。Error通知は従来のERROR_MESSAGE()を維持する。DIAG_MESSAGEや新たなLogging基盤はこのWorkでは追加しない。
- 使用率のBar文字列生成はRenderer・Allocatorに依存しないbaseのprogress_barへ分離する。整数演算で端数を切り捨て、乗算Overflowを回避する。表示のSemanticおよびReport整形は呼び出し側が所有する。

### Rejected Alternatives

- Applicationで全Manager Statusを集約・換算する方式: Rendererの内部構成とGeometry Semanticが上位へ流出する。
- Frontendの集約Statusを公開型として上位へ渡す方式、および共通Fieldを別の共通構造体にする方式: 現時点の利用要求に対して不要な公開契約・抽象化を増やす。
- 通常Status取得のためCanonical Validatorを毎回実行する方式: 観測とIntegrity診断を混同し、不要な検査Costを生む。
- Report用途を既存Message Severityに追加する方式: SeverityとReport用途を混在させる。既存fprintf()によるReport方式に揃える。

### Consequences / Revisit Conditions

2026-09-26の「Runtime StatusとValidation Reportを分離し、diagnostic policyをApplicationに配置する」Decisionのうち、PresentationをApplicationへ一律集約する部分を更新する。Runtime StatusとValidationの分離、Applicationによる診断起動Policyとsystem-wide orchestrationは維持する。2026-12-10のOwnership / Config実装確定Decisionに記載したGPU Buffer Diagnosticsの後続Workは完了した。新たなGPU Buffer共有、Registry統合、Backend変更は行わない。

上位で個別GPU Statusを消費する実需要（画面表示、外部転送等）が生じた場合は公開Snapshot / 出力契約を再評価する。上位Validation Report、DEEP設定と破損時の走査安全性、CPU Bar Graph、全Subsystem解体後のGeneral Allocator Status、project-wide Pointer Validation / Fail-stopは別Taskへ引き継ぐ。

### Verification Status

開発者による既存描画経路の回帰確認（V-00完了）、Range / Linear Range Allocator Status各8項目PASS、Buffer ManagerのStatus確認、全9 BufferのRuntime Status表示およびProgress Bar 21項目PASSを確認した。2026-12-11のSource差分Reviewでは変更8 CファイルのC11 Syntax Check（DEBUG / TEST / RELEASE × ENABLE_VALID_DEEP 0 / 1、48件）とProgress Barの10万件の整数参照値比較が成功。以後のapplication_destroy()局所Fail-stop、fprintf()移行および改行修正はSource Reviewで確認した。全環境のClean Build / Link、全Failure InjectionおよびCommit / Mergeの実行結果は別途確認する。

---

## Decision: Texture ResourceのIdentityと描画時のTexture Unit Bindingを分離する

**Status:** Accepted / Implementation Pending  
**Date:** 2026-12-11  
**Scope:** TODO-003 / Texture GPU Resource / Renderer Backend / Renderer Frontend / Font Rendering

> **Follow-up (2026-12-12):** 実装結果は2026-12-12「Texture Unitを描画契約とし、Upload用BindingをResource生成内部へ閉じる」を参照。Unit割当はDiffuse=0 / Normal=1 / Specular=2に更新された。以下は当時の合意。

### Context

Renderer Frontend直下にTexture Registryを配置し、通常UI Meshと今後実装するTextured Meshから共用するOwnership構造を整備した。

現行GL33 Texture BackendはTexture Instanceに`unit_number`を保持し、Resource CreateおよびImportの時点でTexture Unitを指定する。Texture RegistryはResource Nameによって既存Resourceを解決するため、同じNameのResourceを異なるUnit指定でImportしても、既存InstanceのUnitは変更されない。Font Registryでも同一Atlas Assetの登録済みGPU Resourceを再利用するため同様の問題が生じ得る。

これから導入するDefault Diffuse / Specular Mapには同じWhite Textureを利用できるが、InstanceにUnitを固定したままではUnit 0とUnit 1のために別々のGPU Resourceを生成する必要がある。Textureの内容・Identity・Lifetimeを描画経路固有のBindingに依存させる理由はない。

### Decision

Texture Instanceは描画用Texture Unit Numberを所有・保持しない。UnitはResource CreateやImportの契約から除去し、描画時のBind / UnbindのOperation引数とする。

Renderer Frontendが各描画経路のSamplerの用途に応じてUnitを決定する。現段階では固定された描画経路別の割当で十分であり、動的なTexture Unit Allocatorは導入しない。Sampler Uniformの設定と実際のBindingはFrontendが整合させる。

| 描画経路 / Sampler | Texture Unit |
|---|---:|
| UI Mesh | 0 |
| Static / Dynamic UI Text Mesh | 0 |
| Textured Mesh Diffuse | 0 |
| Textured Mesh Specular | 1 |
| Textured Mesh Normal | 2 |

Texture RegistryはResource Identity、登録状態、Reference RightおよびLifetimeを管理する。Texture GPU ResourceはBackend Textureを所有し、Backendは指定されたUnitへのBinding Mechanismを提供する。同一GPU Textureは複数UnitへBinding可能なものとして扱い、UnitはRegistryのIdentity Keyとしない。

Texture Parameter設定・GPU Uploadのための一時Bindingは、描画経路のSampler / Unit割当とは別の操作契約とする。Storage操作によって描画用Bindingを意図せず変更しないためのState管理と、Backend / GPU Resource間の具体的な操作分担は実装前に確定する。従来のTightly Packed Pixel Data契約は維持する。

### Rationale / Considered Alternatives

- Texture InstanceにUnitを保持する方式は従来の単一Sampler経路では成立したが、複数Sampler・複数描画経路の間で同一Resourceを再利用する際に制約となる。
- Resource NameとUnitの組をRegistry Keyにする方式や、用途ごとに同一Pixel DataのGPU Textureを生成する方式は、Bindingの違いだけでResource IdentityとLifetimeを分断するため採用しない。
- Frontendが描画に必要なBindingを明示的に決定することで、既存のRegistryとMeshのID参照方式を維持し、複数Unitへの再利用を可能にする。
- Unit割当を動的なResource管理機構へ発展させるのは、固定Sampler契約で対応できない具体的な要求が生じてから検討する。

### Consequences / Supersession

- Backend Textureの永続的なUnit FieldとそのValidator条件を廃止する。Operation引数の妥当性とDevice制約は適切なBoundaryで検査し、包括的Device Capability / GPU Error Policyは独立Workのままとする。
- Texture GPU Resource、Backend concrete / vtable / wrapper、Texture / Font Pipeline、Frontend Import / Draw、既存caller・テストを整合させる。通常TextureとFont Registryを統合することは要求しない。
- 2026-11-26「TextureのCPU側Pixel RepresentationとGPU側Storage Formatを分離する」のうち、UnitをResource Create時に指定する契約を置き換える。Pixel RepresentationとGPU Storage FormatのSemantic分離は維持する。
- 2026-11-24「Renderer Resource Ownershipの再構成は描画Resource群の実装後に再評価する」および2026-12-09「Default Textureの生成統括と登録ResourceのOwnershipを分離する」で保留していたTexture ObjectとUnit Bindingの分離を、TODO-003の先行Workとして実施する。他のRegistry統合・Resource Domain再編等の保留は解除しない。

---

## Decision: Builtin Textureを静的Assetとし、Renderer Frontend初期化時に登録する

> **Follow-up (2026-12-22):** 2026-12-22 DecisionでRegistry Create内の生成・登録、固定ID・固定Reference Count、Solid Color存続を実装結果に合わせて確定した。旧Frontend側独立登録・Solid Color廃止部分は更新対象。

**Status:** Accepted / Implementation Pending  
**Date:** 2026-12-11  
**Scope:** TODO-003 / Builtin Texture / Default Texture / Texture Registry / Renderer Frontend

### Context

2026-12-09にDefault Textureの生成統括をRenderer Frontend、登録後のOwnershipをTexture Registryに分離することを決定した。

通常のTexture Importでは外部BMPのLoadや単色Pixel Dataの実行時生成を行うが、Engine内部で既知のDefault Textureについてこれらの処理を要求する必要はない。Font Atlasと同じくコンパイル時に組み込まれた静的Assetとして提供できる。また、Texture UnitをResourceから分離するため用途別に同一White Textureを重複生成する必要もなくなる。

### Decision

Builtin Textureは実行ファイルに組み込む読み取り専用のPixel Dataと、それを解釈するために必要なMetadataとして定義する。Asset Moduleは外部File Load、GPU Resource生成、Registry登録、Texture Unit割当を行わない。1×1の単色Assetは静的constデータで十分であり、複雑なAsset追加の実需要が生じるまで専用Offline Toolを要求しない。

以下の5種類を用意する。いずれも1×1のRGB8 Textureとして生成・登録する。

| Builtin Asset | RGB値 | 用途 |
|---|---|---|
| Red | (255, 0, 0) | UI / Debug |
| Green | (0, 255, 0) | UI / Debug |
| Blue | (0, 0, 255) | UI / Debug |
| White | (255, 255, 255) | UI / Default Diffuse / Default Specular |
| Flat Normal | (128, 128, 255) | Default Normal |

Builtin TextureはEngineに組み込まれたTextureという分類、Default TextureはMapが未指定の場合の利用目的であり、両者を同一概念とはしない。Default Diffuse / Specularでは同一White Texture IDを利用する。Default Normalの量子化誤差はTextured Mesh側の検証で考慮する。明示的に指定した外部TextureのImport失敗は未指定と区別し、Builtinへの暗黙Fallbackは行わない。

Renderer Frontend CreateでRegistry生成後にBuiltin AssetからGPU Resourceを生成・登録し、Frontendの正常終了時に全Builtinの存在を保証する。Texture Registry Create自体にGPU生成用Backend Context依存を持ち込まない。登録成功時にGPU ResourceのOwnershipをTexture Registryへ移転する。

Builtin Textureは通常Resourceと同じRegistryで有効なIDを持つが、通常Reference Countによる破棄対象とはしない。Frontendの生存期間中は利用可能であり、登録後のGPU ResourceはRegistryのDeinitializeで破棄する。

### Rationale / Considered Alternatives

- File Loadや動的Pixel生成に依存する方式は、既知で不変の小さなAssetに不要な処理やAllocationを追加する。
- Static AssetはGPU ResourceのLifetimeを代替しない。GPU Resourceの生成・登録はFrontendが統括し、登録後はRegistryが所有する従来の責務分離を維持する。
- Builtinを通常のReference Countだけで管理すると、全MeshがReleaseした時点でDefaultの存在保証を失う。BuiltinのLifetimeを通常の利用権と区別することで、Meshは用途に応じた有効IDを利用できる。

### Consequences / Supersession

- 2026-12-09「Default Textureの生成統括と登録ResourceのOwnershipを分離する」のうち、実行時CPU Resourceの生成・登録と用途別Whiteの重複を前提とする部分を置き換える。Frontendの初期化完了時の存在保証、Registryの所有、予約Resource Name・Registry発行ID、通常Reference Count対象外、Map未指定とImport失敗の区別を継承する。
- Registry EntryのBuiltin識別、予約Nameの具体値、衝突防止、容量・ID範囲、取得API、通常Acquire / Release / Lookupとの境界は専用Workplanの詳細設計で確定する。具体的なState表現や通常Resource容量との別枠化は現時点で実装済み・確定済みとはしない。
- 部分初期化で回復可能な失敗が生じた場合、未登録GPU Resourceは生成側が、登録済みGPU ResourceはRegistryが破棄する。登録Resourceの破棄をBackend Contextの終了およびSubsystem Allocator Rollbackより先に行う必要がある。DATA_CORRUPTED時は既存のFail-stop契約を維持する。
- test_sceneの実行時単色TextureをBuiltin Textureに置換し、既存BMP Textureの描画経路は維持する。置換に伴い不要となるSolid Color Import API / helperは残さない。正確なAPI名・Scene設定は実装時に確定する。

---

## Decision: GPU Upload用CPU DataのLifetimeを登録済みRenderer Resourceから分離する

**Status:** Accepted / Implementation Pending  
**Date:** 2026-12-11  
**Scope:** TODO-003 / Texture / Geometry / Resource Pipeline / Resource Ownership / CPU and GPU Data Lifetime

> **Follow-up (2026-12-12):** Texture側はB-02実装完了。2026-12-12「通常TextureのCPU Pixel DataをPipelineの一時所有とし、Texture ResourceをGPU側の長寿命Resourceとする」を参照。Geometry側はB-08未着手。以下は当時の合意。

### Context

現行Texture RegistryはResource Name、CPU Texture Resource、GPU Texture Resourceを一組として所有する。BMP等から得たPixel DataはGPU Upload後もCPU側のAllocationに残る。しかし通常描画はGPU Resourceを使用し、最新SourceではTexture RegistryのCPU Resource取得APIに呼出元はない。

Line / Static Point / UI / Untextured Geometry RegistryでもGPU RangeとともにCPU Geometryを保持している。描画に必要なのはGPU側のRangeである一方、Untextured MeshのLocal AABB取得ではCPU Vertex Dataを再走査している。このAPIはSTL ViewerやRobot ModelのDebug AABB生成で利用される。

Static / Dynamic Textは既に一時CPU Geometryと描画用MeshのLifetimeを分離している。Dynamic Pointの更新元DataもScene等のProducer側で管理する。この考え方を既存のTexture / Geometry Resourceへ展開する。

### Decision

RendererはGPU ResourceおよびResource管理・描画・既存機能のために必要なMetadataを保持する。GPU Uploadのためだけに確保したCPU Pixel / Vertex / Index Dataの永続所有は廃止する。

通常Texture ImportではLoader等が生成したPixel DataをPipelineの一時所有下に置き、GPU Resource生成・Upload時にBorrowとして利用する。入力Dataの寿命が不要となるBackend契約を確認した上で、GPU Upload後に一時Dataを解放する。Builtin TextureやFont Atlas等の静的const AssetはCopy・AllocatorへのOwnership移譲・Freeの対象としない。

GeometryについてもImport時に利用するCPU Geometryと、GPU Rangeおよび登録済みMetadataのLifetimeを分離する。Geometry RegistryはResource Name、Reference Count、GPU Rangeおよび各Geometryの利用上必要なMetadataを管理する。GPU Buffer StorageとRange管理のOwnerは従来どおりGPU Buffer Managerとする。CPU GeometryのIdentityにResource Nameを埋め込まない。

Untextured MeshのLocal AABBはImport時にCPU Geometryから計算し、必要なMetadataとして保持する方式を基本とする。既存Local AABB取得APIは保存済みMetadataを利用する構造に移行し、STL Viewer / Robot Model等の利用契約を維持する。すべてのGeometryに一律にAABBや追加Metadataを要求しない。

Dynamic Dataは更新元のProducerが必要なLifetimeで保持する。RendererがGPU Uploadのために永続的なCPU複製を持つことは要求しない。Font Layoutに必要なAsset / Glyph情報、Static Asset Storage、他のConsumerが自身の用途で所有するCPU Dataはこの廃止対象ではない。

### Rationale / Considered Alternatives

- 大規模Texture・Geometry Assetを扱う前に、描画に不要なCPU Allocationを保持し続ける構造を解消する。
- CPU Data保持を一律にRendererの責務とする方式は、将来のCollision / Asset Processing等の実際の利用要件を描画ResourceのLifetimeへ混入させる。別ConsumerがCPU Geometryを必要とする場合には、そのConsumerのOwnershipと必要なDataを別途設計する。
- Local AABB等は必要となる情報だけをImport時に計算して保持することで、全Vertex Dataの永続所有と取得時の反復走査を避けられる。
- Resource Identity、GPU Rangeの解放、通常Reference Right、Registration CommitとRollbackという既存Registryの役割はCPU Data所有廃止によって失われない。

### Consequences / Supersession

- 2026-08-30「Texture RegistryをCPU / GPU Texture Resourceのownership commit boundaryとする」のうち、CPU Texture ResourceをGPU ResourceとともにRegistryへmoveして永続所有する部分を置き換える。登録成功を長寿命GPU ResourceのOwnership Commitとする原則、およびPipelineの一時Ownershipと失敗時の責務分離は維持する。
- 2026-09-02「Geometry resource identityはRegistryが所有しCPU Geometryへ埋め込まない」のうち、CPU GeometryをRegistryが永続所有する部分を置き換える。IdentityのAuthorityをRegistryへ置く判断は維持する。一時Geometryの内部Arrayに関する既存Memory Layoutの判断を一律に否定しない。
- CPU Texture Resource所有廃止に伴い、過去のCPU Texture Resource Validation / Storage Ownershipに関するDecision（「Texture resource validation responsibilityをBMP Loader / Resource Core / Texture CPU Resourceへ分離する」および2026-11-26のPixel Representation分離Decision）の適用先を再評価する。BMP LoaderのExternal Format検証・Normalization、CPU Pixel LayoutとGPU Storage FormatのSemantic分離、必要なByte数のchecked arithmeticおよび成立済みResourceのIntegrityを保証する責務は維持する。不要となるObjectのためだけにValidatorや変換APIを残さない。
- CPU Resource取得API、不要なSolid Color API / helper、旧Unit引数・State条件等は利用箇所の消滅を確認して削除する。残る一時Geometry型やLoaderのPixel Layout契約を無条件に廃止しない。
- Texture側とGeometry側の移行は独立したCheckpointとする。GPU Range / Metadata / Reference Right、正常・回復可能な失敗時のOwnership ClosureおよびDATA_CORRUPTED時のFail-stopを既存Policyに従って整合させる。
- Texture / Geometry Registry全面統合、Resource Service新設、Collision Geometryの設計、GPU Context喪失後の自動再Upload、Frame Allocator導入は本Decisionの対象外とする。

### Related Work / Verification Status

実施計画は `glce_builtin_texture_resource_refactoring_workplan.md`（TODO-003の先行Work）を参照する。親 `glce_textured_mesh_workplan.md` のD-01 / I-01 / I-02 / V-01との対応を維持し、本先行Work完了後にTextured Mesh本体の設計・実装へ進む。

本日の3件のDecisionは `glce_source_context(20261211-032957).txt` の関連Module調査と設計合意に基づく。2026-12-09〜11のOwnership / Config移管およびGPU Buffer Diagnosticsの完了実績とは区別し、今回のUnit分離、Builtin登録、CPU Data所有廃止はImplementation Pendingとする。本追記時点でSource変更、Build / Runtime / Failure Injection、Commit / Mergeは実施していない。


---

## Decision: Texture Unitを描画契約とし、Upload用BindingをResource生成内部へ閉じる

**Status:** Accepted / Implemented（B-01）  
**Date:** 2026-12-12  
**Scope:** TODO-003 / Renderer Core / Texture Resource / Backend / Font

### Decision / Rationale

2026-12-11「Texture ResourceのIdentityと描画時のTexture Unit Bindingを分離する」の実装結果を確定する。Texture ObjectのIdentityはUnitによらない。Backend TextureにUnitを保存せず、Create / ImportからUnit引数を除去し、Draw時のBind / Unbindに指定する。

Renderer Coreの `renderer_types.h` に `texture_unit_index_t` とそのvalidity predicateを置く。現在の割当は以下の通り。以前のDecisionにあるSpecular 1 / Normal 2の割当を置き換える。

| Semantic | Unit |
|---|---:|
| TEXTURE_UNIT_DIFFUSE | 0 |
| TEXTURE_UNIT_NORMAL | 1 |
| TEXTURE_UNIT_SPECULAR | 2 |

通常UIとStatic / Dynamic Textは `TEXTURE_UNIT_DIFFUSE` を使用する。将来のBuiltin WhiteはDiffuse / Specular（0 / 2）に同じTexture IDを利用する方針であり、Builtin自体は未実装。

`texture_resource_create()` は内部のUpload Unit 0で対象TextureをBindし、Parameter / Pixel Uploadを行い、Unbindする。Upload Unitは操作上の一時値であり、ResourceのIdentityでもDraw用の用途指定でもない。CreateにUnitを渡して保持する方式や、UnitをRegistry Keyにする方式は採用しない。任意の既存BindingやActive Unitを保存・復元する保証は追加しない。Storage操作とDraw操作の順序・State契約を守る。包括的Device Capability、GPU Error Handlingは独立Workに残す。

### Verification / Remaining Scope

開発者環境でBuildと既存描画の成功を確認した。Source / Diff Reviewと、関連Texture / Font APIのDoxygen整備を行った。複数Unit同時Bindingの実機検証、全Mode、全Failure Path、Commit / Mergeは未確認。詳細進捗は専用Workplan B-01 / V-B01を参照する。

---

## Decision: 通常TextureのCPU Pixel DataをPipelineの一時所有とし、Texture ResourceをGPU側の長寿命Resourceとする

**Status:** Accepted / Implemented（Texture側 B-02。Geometry側 B-08は未着手）  
**Date:** 2026-12-12  
**Scope:** TODO-003 / Texture Loader / Pipeline / Registry / Texture Resource / Font

### Decision / Rationale

2026-12-11「GPU Upload用CPU DataのLifetimeを登録済みRenderer Resourceから分離する」のTexture側を実装した。BMP Loader / Solid Color生成によるPixel DataはPipelineが一時所有し、Texture Resource Createにborrowとして渡す。Upload成功後、Registryへの登録前にCPU Pixel Dataを解放する。RegistryはName、Reference Count、Texture Resourceを所有する。登録成功はResource Ownershipのcommit boundaryであり、回復可能な失敗時には一時Dataと未登録Resourceを生成側が解放する。DATA_CORRUPTED時のFail-stop契約を維持する。

旧 `texture_cpu_resource_t` とその取得・破棄等のAPIは廃止し、`texture_gpu_resource_t` / Moduleを `texture_resource_t` / `texture_resource` に改名した。CPU Pixel Layoutは引き続き必要な値表現であり、`texture_pixel_layout_t`（int32_t width / height、uint8_t channel_count）を `texture_resource.h` に配置する。旧 `texture_types.h` を統合する。BMP固有LayoutはLoader内の責務とし、正規化済みPixel Layout、Byte Size、Formatの契約を保持する。BMP bit_countの許容範囲の不整合はSource TODOとして保留する。

Font Registryは独立Domainを維持し、静的Font Atlas Assetをborrowし、Texture Resourceを所有する。Font固有の生成入口 `font_gpu_resource` は維持し、共通Texture Resourceを利用する。Font Atlas / Glyph情報は廃止対象ではない。

Allocation方式は各独立ObjectのModule内に閉じる。`texture_resource_is_valid()` は自身のAllocation Validityを検査し、Backend TextureについてはそのValidatorへ委譲する。GL33 concreteのValidatorは自身のAllocation Validityを検査する。RegistryがChild TextureのAllocatorを直接仮定しない。これは最新版 `validation_policy.md` §3.5 / §4.3 / §4.4への適合であり、Policyの変更ではない。

### Verification / Remaining Scope

開発者によるBuild / 描画成功報告とSource / Diff Reviewを反映する。Texture / FontのResource、Registry、Pipeline、BMP Loader、Renderer Core、Backend Texture関連のDoxygenを整備した。Frontend / Scene / ApplicationのDoxygenは後続変更まで保留する。全Mode、Failure Injection、Allocation残留の包括テスト、Commit / Mergeは未確認。

Geometry CPU Resource所有廃止は別Checkpoint B-08として次回先行する。Local AABB等の必要Metadataを残し、現行のGPU RangeとReference Rightの契約を維持する。Builtin Texture（B-03〜B-07）およびTextured Mesh本体は未実装。既存のBuiltin Decisionは実装待ちのままとする。


---

## Decision: GeometryをGPU側の形状Resourceとして再定義し、CPU入力とResource Importの責務を分離する

**Status:** Accepted / Implementation Pending（B-08）  
**Date:** 2026-12-12  
**Scope:** TODO-003 / Static Geometry / Geometry Registry / Geometry Pipeline / Renderer Frontend / CPU and GPU Data Lifetime

### Context

2026-12-11「GPU Upload用CPU DataのLifetimeを登録済みRenderer Resourceから分離する」に従い、Texture側はB-02でCPU Pixel Dataの永続所有を廃止した。Geometry側も同様にUpload専用CPU Vertex / Index Dataを保持しない方針である。

しかし現行のStatic Geometryは主にCPU Vertex / Index Dataを所有し、描画に使用するGPU RangeはGeometry Registry Entryが直接保持している。CPU Dataの永続所有を単純に廃止すると、Geometry Object自体の存在意義が失われ、Registryが描画形状の実体と管理責務を兼ねることになる。また、生成元ごとのGeometry Create / Import経路にResource処理が分散している。

そこで、Geometryを廃止するのではなく、描画形状そのもののSemantic Ownerとして再定義する。

### Decision

B-08の対象はRegistry管理下のLine / Static Point / Untextured / UI Geometryとする。

- `xxx_mesh_geometry_t` はGPU側の長寿命Geometry Resourceであり、自身のGPU Allocation Descriptor / Range、描画形状に必要な情報および必要時のLocal Boundsを所有する。Line / Static Point / UntexturedはVBO Range、UIはVBO / EBO Rangeを所有する。既存Opaque型を基本とする。
- GPU Buffer ManagerはBuffer StorageとRange Allocation管理のOwnerである。Geometryは自身のAllocationをManagerへ返却する責務を持つが、ManagerやBuffer全体を所有しない。Registry / Manager自体は従来どおりRenderer Frontendが直接所有する。
- Geometry RegistryはResource Name、Reference Count、Geometry Resourceを所有し、登録状態・Identity・Reference Rightを管理する。Range / BoundsをRegistry Entryの独立Fieldとして重複所有しない。GeometryのCanonical ValidityはChild Validatorへ委譲する。
- Geometry Createは生成元に依存しない完成済みVertex / Index Dataをborrowする。Non-indexedは `xxx_mesh_geometry_create_from_vertices()`、Indexedは `xxx_mesh_geometry_create_from_indexed_data()` を基本とする。Indexedにまで同じAPI名を強制しない。Createは入力検査、要求されたBoundsの算出、GPU Allocation / Upload、Draw Rangeの確定およびPostconditionを担当する。Upload用CPU Dataの永続複製を持たない。DestroyはGPU Allocation解放の結果を扱うResult Code付きAPIとする。
- Loader / GeneratorはCPU Dataの生成とその入力・出力契約を担当する。PipelineがLoader等から取得したDataはPipelineが一時所有し、外部CallerのDataはCallerが所有する。Create / Upload時のborrowが終了し、Backendが入力Dataの寿命を要求しなくなった時点で各Ownerが解放できる。
- Geometry Pipelineは同名Resourceの確認・Acquire、新規Geometry Create / Register、Releaseを統括する。File Import等に必要なWrapperは残してよいが、生成元別にGPU Upload、Registry登録、失敗時処理を重複実装しない。既存同名ResourceをAcquireできる場合、Fileの再読込やGeometry再生成は行わない。
- Registry登録成功をGeometry Ownership Commitとする。登録失敗時は未登録Geometryを生成側が解放し、最終Release / Registry DeinitializeではGeometry Destroyへ委譲する。VBO / EBOの部分成功を含むRecoverable FailureでOwnershipを閉じ、DATA_CORRUPTED確定後は通常Rollbackを行わず既存Fail-stop契約に従う。Managerが有効なLifetime中にGeometryを解放する。
- Mesh Assembly（Geometry / Material / Textureの取得・組合せ、部分失敗Rollback）は当面Renderer Frontendが担当する。新しい `xxx_mesh_pipeline` は今回導入しない。FrontendからSceneへは既存のMesh Value / Resource Reference Rightを提供し、内部Geometry PointerやGPU Rangeを露出しない。

### Rationale / Considered Alternatives

- Geometryを廃止してRegistryにGPU RangeとMetadataを直接持たせる方式では、Resource実体のSemantic Validation、GPU Allocation Lifecycle、形状固有情報の責務がIdentity / Reference管理に混入する。Texture Resourceと同様にResource実体とRegistryの責務を分ける。
- CPU Vertex DataをGeometryが一律に永続所有する方式は採用しない。描画に不要な複製を避け、Bounds等の必要な派生情報だけを入力Dataが生存する間に計算して保持できる。
- FileやAABB等の生成元ごとにGPU Resource Createを分ける必要はない。Loader / Generatorの固有処理とResource化を分離し、Geometry Createの入力を完成済みDataへ揃える。
- Mesh Pipeline新設は将来の選択肢だが、現時点ではFrontendが同じ責務を担える。Textured Mesh導入前の先行Workを必要以上に拡大しない。

### Consequences / Supersession

- 2026-12-11「GPU Upload用CPU DataのLifetimeを登録済みRenderer Resourceから分離する」のうち、Geometry RegistryがGPU RangeとGeometry固有Metadataを直接管理する構成を本Decisionで具体化・置換する。CPU DataのLifetime分離、RegistryによるIdentity / Reference Right管理、GPU Buffer ManagerによるStorage管理の原則は維持する。
- 2026-09-02「Geometry resource identityはRegistryが所有しCPU Geometryへ埋め込まない」のIdentityに関する判断は維持する。永続CPU GeometryをRegistryが所有する構造は採用しない。
- UI Meshの既存固定Quad（4 Vertex / 6 U16 Local Index）を維持し、可変長化は別Workとする。Dynamic PointのScene所有CPU Arrayと既存更新経路、Static / Dynamic UI Textの一時CPU Geometry・共有EBO・Registryを用いない個別Release / 一括Resetは維持する。
- Collision等でCPU Dataを必要とするConsumer、GPU Context喪失時の再Upload、Registry統合・廃止、Resource Service、Mesh集約・Atlas・Batching、Frame Allocatorは今回の対象外とする。将来のTextured GeometryはB-08の契約を基準とする。

### Related Work / Verification Status

TODO-003の先行Work B-08（Geometry Resource Architecture Refactoring）として `glce_builtin_texture_resource_refactoring_workplan.md` に具体実装順序・Done Gateを置く。B-01 / B-02完了後、B-08をB-03〜B-07より先に実施し、その後Textured Mesh本体へ進む。`design_notes.md` および `glce_textured_mesh_workplan.md` と整合させる。

旧独立 `glce_mesh_architecture_refactoring_workplan.md` のうち本DecisionのScopeはB-08へ移管し、残候補は `design_notes.md` §11と `glce_todo.md` TODO-084へ集約する。独立Workplanを現行の先行実装計画としては扱わず、将来の再開時に実需要から具体Workを策定する。既存のMesh ValueとVertical Sliceは維持する。

`glce_source_context(20261212-031735).txt` のLine / Static Point / Untextured / UIからSceneまでの静的調査に基づく設計合意であり、実装は未着手。既存共有Resource、Draw / Release、Partial Failure、Canonical Validation等は移行後に各Vertical Sliceで検証する。本Decision追記時点でSource変更、変更後Build / Runtime / Failure Injection、Commit / Mergeは未実施。

---

## Decision: Local Boundsの生成要求をSceneから伝播し、AABBの数値表現と可視化用Line Geometryを分離する

> **Follow-up (2026-12-29):** 2026-12-29のAABB可視化Decisionにより、Textured / Untextured MeshについてDecision 5のCaller側Vertex生成・Importの責務をRenderer Frontendへ移管した。Optional Local AABBの保持、通常Line Resourceとの分離、座標系・Lifetimeの考え方は維持する。

**Status:** Accepted / Implementation Pending（B-08）  
**Date:** 2026-12-12  
**Scope:** Scene / Model Framework / Renderer Frontend / Geometry Pipeline / Optional Local Bounds / Debug Visualization

### Context

CPU Vertex DataをGeometryが永続所有しない場合、従来のようにUntextured MeshのLocal AABB取得時にVertexを再走査することはできない。一方、すべてのGeometryにBoundsの生成・保持を要求する必要もない。STL ViewerのCamera / Grid / Axisの設定やRobot ModelのDebug AABB表示にはLocal AABBが必要だが、この利用要件はScene / Model Framework側が知る情報である。

またAABBの数値表現とそれを表示するLine Meshは別のResourceであるにもかかわらず、現行にはAABB専用のLine Geometry Create / Pipeline Import / Frontend Import経路が存在している。

### Decision

1. Boundsの生成要求はScene / Model Frameworkが利用目的に応じて決定し、Runtime Import OptionとしてRenderer Frontend、Geometry Pipeline、Geometry Createへ伝播する。Asset固有属性やRenderer内部の暗黙判断にはしない。
2. Geometry Createは要求されたLocal Boundsを入力Vertex Dataから算出する。B-08ではLocal AABBを必要時のみ生成し、GeometryがOptional Child（Owned `aabb_3d_t* local_aabb`、未生成はNULL）として保持・解放する案を基本とする。将来のOBBも同じOwnership原則で拡張できるが、今回はOBB型・算出アルゴリズム・未実装の `create_obb_` Optionを導入しない。具体的な `create_aabb_` Optionの型・配置は実装時に確定する。
3. 登録済みGeometryは不変とし、既存同名Resourceが要求されたBoundsをすべて持つ場合のみAcquireできる。既存Metadataが要求の上位集合であれば再利用可能である。要求不足時はReference Countを変更せず回復可能な失敗を返す（BAD_OPERATION候補。具体Result Mappingは既存公開契約およびValidation Policyに合わせる）。Resource NameによるIdentityは維持する。後付け生成、GPU Readback、暗黙のFile再LoadやAABBからのOBB復元は行わない。
4. STL Viewer / Robot Model Resource Mapは必要なLocal AABB生成をImport時に明示要求する。Debug Axis等のBounds不要Meshでは要求しない。`renderer_frontend_untextured_mesh_local_aabb_get()` はGeometryに保持されたLocal AABBの値をOutputへコピーする。Bounds未生成は正常なGeometry状態であり、取得要求に対しては失敗契約を明示する。Geometry内部のOwned PointerをSceneへ渡さず、Mesh ImportのOutput引数にAABBを追加しない。
5. AABBの数値表現と可視化用Geometryを分離する。AABBの8 cornersから12 Line Segments（24 Line Vertices）を生成する処理を独立Generatorへ移す。Callerが一時Vertex Array（固定長Stack Array等）を所有し、通常の `renderer_frontend_line_mesh_import_from_vertices()` を利用する。GPU側のLine Geometryは通常のLine Resourceとして独立したLifetime / Reference Rightを持つ。
6. 呼出元の移行後、`line_mesh_geometry_create_from_aabbs()`、`line_mesh_geometry_pipeline_import_from_aabb()`、`renderer_frontend_line_mesh_import_from_aabb()` を廃止する。AABB専用Renderer Object / Shader / Draw APIも新設しない。
7. Robot Model Resource MapによるDebug Line Meshの生成・Reference Right・Coordinate Bindingの所有と、Robot個体間の共有を維持する。既存の表示色、命名規則、座標Bindingを維持する。表示するBoxはLocal AABBをWorld Matrixで変換したものであり、World座標軸に平行なAABBを再計算したものではない。

### Rationale / Considered Alternatives

- BoundsがGeometry自身の派生Metadataであることと、その生成の要否をSceneが決定することは矛盾しない。利用要件の判断と計算・Storage Ownershipを分離する。
- 全Vertexの永続保持、全Geometryへの無条件Bounds生成、または取得時のGPU Readback / 再Loadは、現在の描画用途に不要なMemory・処理やLifetime変更を生じさせるため採用しない。
- Mesh ImportのOutputへAABBを追加する方式では、Mesh Resourceの共有・再AcquireとBounds取得の契約が混在する。Geometryに必要時のみ保持し、Frontendの既存Getterから取得する方式を採用する。
- AABBは数値としてのBounding Volumeであり、描画するために生成するVertexは通常のLine Geometryの入力に過ぎない。専用PipelineではなくGeneratorと通常のVertex Importを組み合わせることで、独立Vertical Slice間の依存や派生形状ごとのImport経路の増殖を防ぐ。

### Consequences / Supersession

- 2026-12-11「GPU Upload用CPU DataのLifetimeを登録済みRenderer Resourceから分離する」のLocal AABB保持方針を、Sceneの明示要求・GeometryのOptional Ownership・同名Acquire契約として具体化する。
- 2026-11-01「Debug AABBをModel Resource Mapで自動生成・所有し、Robot個体間で共有する」のDecision 2に記載された専用Frontend Importer経路を、独立Vertex Generatorと通常Line Import経路へ置き換える。それ以外のResource MapによるOwnership、Reference Right、共有、Rollback、Coordinate BindingおよびTransformの判断は維持する。
- OBB、World AABB再計算、Collision / Physics用Geometry、既存Debug Line Resourceの色を含むIdentity設計の再検討は独立Workとする。

### Related Work / Verification Status

実施計画は `glce_builtin_texture_resource_refactoring_workplan.md` のB-08.A / B-08.Bを参照する。Line MeshからVertical Slice単位で移行し、Untextured MeshでOptional Local AABBの契約を確立する。

`glce_source_context(20261212-031735).txt` に基づき、STL ViewerのCamera / Floor Grid / Axis / Debug Box、Sample Robotの同一Motor Geometry共有および複数Robot個体でのResource Map共有、test_sceneのStatic Geometry共有と既存Dynamic / Text経路を設計上確認した。変更後のBuild / 描画、未生成Bounds取得、同名Acquireの要求適合・不足、Allocation Failure / Rollback、最終Releaseは未検証であり、実装後に確認する。


---

## Decision: 名前付きResourceのLoad / Create / Acquire / Releaseを分離する

**Status:** Accepted / Implementation Pending（B-08進行中）  
**Date:** 2026-12-13  
**Scope:** TODO-003 / Resource Pipeline / Renderer Frontend / Scene / Model Framework

### Context

Line GeometryのGPU Range / Optional Local AABB所有への移行がScene接続まで進んだ。現在の `import_from_vertices` 等は同名Resourceが存在すれば入力Dataや生成Optionを使用せずAcquireする。CPU側Verticesを長期保持しない設計では、登録済みResourceに対する利用権取得に初回生成用Dataを要求する意味がなく、入力と動作の不一致も生じる。

### Decision

- Fileベースの `import_from_file` を `load` に整理する。同一Resource Nameが同一Assetを指す契約の下、未登録時にFileを読み込み生成・登録し、登録済みの場合は要求適合を確認して既存ResourceをAcquireする。
- 完成済みCPU Dataを受ける旧 `import_from_vertices` 等は `create_from_vertices` / `create_from_indexed_data` / `create_from_material` など生成内容に応じたCreate系へ移行する。新規生成・登録・初回利用権取得のみを担当し、同名登録済みならBAD_OPERATIONを返す。既存Resource、Reference Count、Outputを変更しない。
- `acquire` は登録済みResourceの利用権取得を担当し、CPU生成元Dataや生成Optionを要求しない。未登録ならBAD_OPERATIONとする。 `release` は取得した利用権の解放を担当する。
- Loadで既存Geometryが要求されたLocal Boundsを持たない場合はBAD_OPERATIONとし、後付け生成しない。Acquireを使用するCallerのBounds要求適合確認の具体的な契約は実装前に確定する。
- FrontendのMesh Assembly / 部分失敗Rollback責務は維持し、Geometry / Material / Textureを独立したResourceとして扱う。部分的に登録済みの場合の取得APIを個別設計する。新たなMesh Registry / Mesh Pipelineを導入しない。
- 既存Decisionに従い、AABBの数値表現とLine Geometryを分離し、AABB専用Importは独立Vertex Generatorと通常Create / Acquireへ置換する。Fontおよび非RegistryのDynamic Point / Static・Dynamic Textの名称・契約は一律変更せず実需に応じて判断する。

### Rationale / Consequences

生成・登録と利用権取得の契約を分け、入力Dataの生存期間を短くできる。同名Resourceに異なるDataを指定しても無視される挙動を排除し、File Assetによる共有と再読込回避は維持する。Model Resource MapのDebug Axisは初回Create後にAcquire、Debug AABBは既存共有ResourceをAcquireできるよう移行する。

2026-12-12「GeometryをGPU側の形状Resourceとして再定義し、CPU入力とResource Importの責務を分離する」のうち同名Importによる暗黙AcquireはFile Loadに限定して置き換える。Resource NameのRegistry所有、GeometryのGPU Range / Optional Bounds所有、Registry登録時のOwnership Commit、最新Validation Policy、回復可能な失敗のRollbackとDATA_CORRUPTED時Fail-stopは維持する。

Resource NameをGeometry等へ移す案、Collision ConsumerのGeometry参照とResource Domain配置、CPU Vertex保持Option、Topology命名再編は後続検討とする。GPU Resourceを保持することのみでRenderer内部限定とはしない。具体的な配置・外部参照契約の確定は本Decisionの対象外。

### Related Work / Verification Status

`glce_textured_mesh_workplan.md` §3A（旧 `glce_builtin_texture_resource_refactoring_workplan.md` のCheckpointを統合）B-08.A〜Eを実施計画とする。旧DecisionのサブWorkplan参照は同一Checkpoint IDで読み替える。

`glce_source_context(20261213-012302).txt` のLine Geometry / Registry / Pipeline / Frontend / Scene、他Static Geometryの未移行状態を確認した。開発者からLine移行後のBuild / 実行可能との報告があるが、多くのSceneはUntextured未移行により未成立。新規API仕様は設計合意のみで、追加Source変更、Build / Runtime、Failure Injection、Commit / Mergeは未実施。


---

## Decision: Resource PipelineをStateful Resource Managerへ再構成し、描画実行とResource管理を分離する

**Status:** Accepted / Implementation Pending（TODO-003 B-08の設計更新）  
**Date:** 2026-12-13  
**Scope:** Geometry / Material / Texture Resource Management / Renderer Frontend / GPU Buffer Manager / Static and Dynamic Rendering

### Context

直前のDecisionで名前付きResourceのLoad / Create / Acquire / Releaseを分離した。Renderer FrontendがRegistryとGPU Buffer Managerを直接所有する現行構造では、Stateless Pipelineに両Instanceを引数で渡す必要があり、FrontendからRegistryのAcquire / Releaseを直接実行することも可能である。単なる中継APIの追加では、Lifecycle Operationの窓口を統一する設計意図を構造によって表現できない。

GeometryがGPU Allocation Descriptor / Draw RangeとOptional Local AABBを所有するようになったため、それらのGeometryを登録するRegistryと、対応するGPU Buffer Managerの組み合わせを一つの長寿命管理単位に固定する合理性が高まった。現行SourceのPhong MaterialはCPU ValueとShader Uniform、Textureは独立したTexture Objectを使用しており、Geometry用VBOへの直接依存はない。異なるResourceの取得と描画時の組み合わせはFrontendに残せる。

### Decision

1. 既存のResource Pipelineを原則としてOpaqueかつStatefulなResource Managerに置き換える。Frontendは各Managerを所有し、個別ResourceのLifecycle OperationをManager経由で行う。既存Pipelineと同等の別Managerを重複して追加しない。
2. Registry管理のGeometry Resource Managerは対応するGeometry RegistryとGPU Buffer Manager（Indexedの場合はVBO用・EBO用）を直接所有する。Geometry自身が個別GPU Range・必要なBoundsを所有し、RegistryがName / ID / Reference Count / Geometryを所有する契約は維持する。Buffer StorageとAllocationのAuthorityはGPU Buffer Managerに残す。GeometryとManagerの対応は構築時に固定し、Frontendに内部Registry / Buffer ManagerへのPointerを公開しない。
3. Lineを最初のVertical Sliceとし、`line_mesh_geometry` → `line_geometry`、`line_mesh_geometry_registry` → `line_geometry_registry`、`line_mesh_geometry_pipeline` → `line_geometry_resource_manager` に改称する。型・API・File・関連Call Siteを整合させる。Mesh Value・Shader・描画用Frontend APIのMesh名称まで一律に変更しない。他Geometryにも同原則を適用するが、TopologyとVertex型に基づく全面的名称再編は今回行わない。
4. Static / DynamicはGPU Data Lifetime / Allocation Policyが異なる独立のResource管理経路として、例えば `static_point_geometry_resource_manager` / `dynamic_point_geometry_resource_manager` に分離する。同一Shader Programの共有と独立VAO / VBOを維持する。DynamicはLinear GPU Buffer Managerを所有し、CPU DataのUploadとFrame境界のResetを担う。Draw RangeはResetまで有効で、Registryや永続Geometry Object、Reference Countを新設しない。SceneによるProducer CPU Data所有を維持する。Static / Dynamic両経路をもつUI Textにも同じ分離原則を適用するが、既存の非Registry Static個別Release・Dynamic Reset・共通EBO初期化後不変契約を維持し、共通EBOの直接Owner・Fontの取り扱い・移行時期は個別設計する。
5. Phong Material Resource ManagerとTexture Resource ManagerはGeometry Resource Managerと並列にFrontendが所有する。Phong Material ManagerはMaterial Registry、Texture ManagerはTexture Registryを所有する。Texture / Phong Materialは複数Meshから同一Managerを共用する。各Manager同士が相互に依存することや、Material ManagerがShaderに依存することは要求しない。FrontendがMesh Assembly、独立Resourceの取得・部分失敗Rollback・Releaseを統括する。TextureのUnit指定はDraw側のFrontendが決定し、ManagerはIDでTextureを解決してBindする。Fontは静的Catalog / Glyph / Atlasの既存契約を踏まえ別途評価する。
6. **Resource ManagerはDrawを実行しない。** Shader / VAOの所有はRender Resourceに維持し、Frontendが描画を統括してBackend Draw APIを呼び出す。ManagerはVBO / EBOのBind・Unbind操作を必要に応じて提供し、VAOのAttribute設定は描画側に残す。Geometry IDに基づくDraw Range、Local AABB、Material IDに基づくPhong Material等のSemantic Getterを維持する。内部Registry / Buffer Managerを取り出すGetterは提供しない。MaterialをShaderへ適用するAPIをManagerに持たせない。
7. 名前付きResourceのLoad / Create / Acquire / Release、既存Resource利用権、Ownership Commit、Optional Bounds、CPU入力の一時Lifetime、DATA_CORRUPTED時のFail-stopを変更しない。GPU Bufferの新規共用やInstance統合を前提とせず、具体要求が発生した場合に独立して再評価する。

### Rationale / Considered Alternatives

- Stateless Pipelineを維持しFrontendから直接Acquireする案は、Lifecycle API境界の一貫性を構造に反映できない。中継APIだけを追加する方式やInternal HeaderによるMutation API制限案に対し、Opaque ManagerのOwnershipによって通常の公開APIから内部RegistryやManagerに到達できない構造を選ぶ。
- Geometry Registryと対応VBO Managerの組をConstructorで固定することで、誤ったInstanceの組み合わせを渡す余地を減らし、個別AllocationとそのBacking StorageのLifetimeを局所管理できる。
- GPU BufferはVertex Format / Topology / Allocation Policy / Data Lifetimeに基づく現在の専用Instance構成を維持する。共有可能性を否定しないが、それだけを理由にFrontend直下の直接所有や共用Storage機構を強制しない。
- Draw Range Getterを廃止するためにManagerがDrawを実行する案は、Resource管理と描画実行を混在させるため採用しない。Material適用のためにShader依存を導入する案も採用しない。Semantic GetterはResource内部実装の露出とは区別する。

### Consequences / Supersession

- 2026-12-09のRegistry / GPU Buffer Manager直接Ownership移管、2026-12-10の実装確定Decision、2026-12-12のGeometry再定義Decisionのうち、Frontend直下で個別Registry / GPU Buffer Managerを直接所有するTargetを、移行対象ManagerによるOwnershipに置き換える。当時の実装完了記録は履歴として維持する。共通Texture / Phong Materialの共有、Shader / VAO分離、Capacityの独立したSemantic、GPU Buffer Sharing Policy、Diagnosticsの成果は維持する。
- 既存Configの論理Capacity・最大同時Allocation数・GPU Budgetを変更せず、Managerに対応するConfigの配置、checked arithmetic、Alignment / Usage決定箇所、Validator深度、具体API名、Result MappingをLineの実装前に決める。Subsystem Allocatorを使用するObjectのdeinitialize / backing storage解放契約を確認し、機械的にdestroyへ改名しない。
- Managerを先に構築し、その実際のVBO / EBOをVAOに関連付ける。特にEBOのBind / Unbind順序、部分構築Rollback、VAOとGeometryの解放をBacking Bufferより先に完了する順序、Backend ContextのLifetimeを保証する。Frontend Canonical ValidatorはManagerを通じてChildへ委譲する。Status / DiagnosticsもManagerを通じて取得し、既存表示の意味を維持する。
- 最新の取得API DecisionのFont / 非Registry経路の一律変更禁止を維持しつつ、Static / Dynamic管理単位の分離を設計Targetに追加する。Font・Text共通EBOのOwnerと実装時期、AcquireでBounds要求を確認する具体契約、Frontendの複合Resource取得APIは未確定。Resource DomainのDirectory移動、Registry存廃、GPU Buffer統合、Mesh Pipeline、CPU Vertex保持Option等は対象外。

### Related Work / Verification Status

`glce_source_context(20261213-012302).txt` の `phong_material_pipeline` / Registry / material_types、Untextured MeshのImport / Release / Draw、Shader Material Uniform設定、Texture Pipeline / Resource / Registry / GL33 Texture転送、VAO Attribute初期化を静的調査した。Phong Material・TextureからGeometry用VBOへの直接依存は確認されなかった。Textured Meshは未実装で5種IDのWorkplanと設計上整合することを確認した。新Managerは未実装であり、Build / 実機描画 / Failure Injection / 性能・コード量改善は未確認。

B-08.AでLineの局所設計、変更、Review、利用可能な描画経路の確認を行い、成立を確認してB-08.B〜Eへ展開する。実装順・停止条件は `glce_textured_mesh_workplan.md` を正本とする。既存WorkのScopeを無条件に拡張せず、Lineで設計を検証した後は新規要求のないArchitecture変更を保留し、Textured Meshに戻る。

---

## Decision: Line Geometry Resource Managerの実装を基準にResource LifecycleとAABB可視化の契約を具体化する

> **Follow-up (2026-12-29):** 2026-12-29のAABB可視化Decisionにより、Textured / Untextured Mesh向けの変換・Resource生成の公開境界をRenderer Frontendに置く。Line Geometry Resource Manager自体の通常Resource操作は維持する。

**Status:** Accepted / Line実装・基本描画確認済み（他Sliceへの展開・横断整備は継続）  
**Date:** 2026-12-14  
**Scope:** Line Geometry / Registry / Resource Manager / Renderer Frontend / Geometry Conversion / Scene

### Context

先行DecisionでGeometryのGPU Range / Optional Local AABB所有、名前付きResourceの操作分離、Opaque Stateful Resource ManagerへのOwner移管を決定した。本DecisionはLine Vertical Sliceでの具体化および移行中の設計判断を記録する。先行Decisionの当時の未実装記録は履歴として残す。

### Decision

1. `line_geometry_resource_manager` は対応するRegistryとVBO用GPU Buffer Managerを所有する。FrontendはResource ManagerとShader / VAOを所有するRender Resourceを別々に管理する。VAO初期化時には構築済みManagerのVBOをBindしAttributeを設定する。Resource ManagerはDrawを行わず、Draw Range / Local AABBのSemantic GetterおよびVBO Bind / Unbindを提供する。内部Registry / Buffer ManagerのPointerは公開しない。
2. LineのManager Lifecycleは `line_geometry_resource_manager_create()` / `line_geometry_resource_manager_deinitialize()` とする。Subsystem Allocator由来のObjectについて論理的DeinitializeとBacking Storageの解放を区別する。VAO・登録Geometryの解放とBuffer Managerの終了順序、BackendのLifetimeを維持する。Frontendの既存ConfigのRegistry Capacity、Line数によるVBO Capacity、最大同時Allocation数の意味を維持し、ManagerでLine数からByte Sizeへchecked arithmeticで変換する。
3. Managerの個別Resource操作は `resource_create` / `resource_acquire` / `resource_release` / `resource_exists` に分離する。Createは完成済みVerticesを受けて新規登録し、同名登録済みならBAD_OPERATIONとする。Acquireは既存Resourceの利用権を取得し、未登録ならBAD_OPERATIONとする。Existsは名前による存在判定に成功しても利用権を取得せず、未登録は正常なfalseとして扱う。RegistryがName / ID / Reference Count / Geometryを管理し、最終ReleaseでGeometryのGPU Range等を解放する。登録成功をOwnership Commitとする。FrontendのLine Mesh Create / Acquire / Releaseおよび `renderer_frontend_line_geometry_resource_exists()` からこれらを利用する。
4. AABBの数値表現から描画用Vertexへの変換は既存 `geometries/conversion` に置く。 `geometry_conversion_aabb_3d_to_line_vertices()` はCallerが用意した24 Vertex（12 Edge）の配列へ変換する。Managerの `import_from_aabb` は廃止し、Callerが変換して通常Resource Createを呼ぶ。既存のDebug AABBを共有する場合は変換を省略し、必ずAcquireして利用権を取得する。Existsの結果からIDを推定したりAcquireを省略したりしない。Local座標のAABBに対象MeshのTransformを適用する既存表示契約は維持する。
5. RegistryはOperationに対応したResultを返す。Managerの成立済み内部Objectを終了する際の想定外の失敗は、複合的な内部状態の破損としてDATA_CORRUPTEDへ集約する。通常のResource取得・生成の回復可能な失敗と区別し、回復可能な失敗に対してRollback、DATA_CORRUPTED確定後はFail-stopの既存方針を維持する。
6. Manager Validatorは自身の状態と下位ObjectのCanonical Validatorを用い、意味のある別のShallow Validatorを設ける必要がない場合は分離しない。これは今回のManagerの判断であって全Moduleの一律変更ではない。Registry Entryと特定Buffer ManagerのAllocation所属・範囲相互関係を横断検査する方針や `general_allocator_ptr_is_allocated()` の使用基準の統一、既存void Destroy / DeinitializeのResult化は独立TODO-025に残す。
7. 現時点でVertex配列の数値はTrusted Dataとする。Pointer / Count / checked arithmetic / Upload等の既存契約は維持するが、各Vertex成分のNaN / Inf検査はPolicy未確定につき今回追加しない。これは全Geometryの有限値Policyを確定する判断ではない。
8. GPU BufferのStatusはManagerの `line_geometry_resource_manager_vbo_status_get()` から値として取得する。診断のために内部Buffer Managerを取り出さない。FrontendのLine Status再接続と既存Line単位の表示の整合、変更した公開契約・Doxygenの更新は他Geometry移行後にまとめる。Registry全体・Resource Manager全体のStatus APIやCreate-on-miss付きAcquireの追加は今回は行わない。

### Rationale / Consequences

- 形状生成とGPU Resource管理を切り離し、完成済みVertex入力のCreate経路をAABB可視化にも再利用する。AABB専用Resource APIや新しいConversion階層を必要としない。
- ExistsとAcquireを別々の操作として扱うことで、描画用Debug Boxの共有とReference Countの契約を明確にする。Existsのみでは参照先IDが得られず、利用権も成立しない。Sample Robotで発生したAABBの位置・姿勢の異常は、既存Resource分岐でAcquireするよう修正し開発者が復旧を確認した。
- Lineを他Sliceの実装基準にする。ただしUntexturedのGeometry / Phong Materialの複合取得、Indexed Buffer、Static / Dynamic、Texture / Font固有の契約は各Sliceで設計する。Lineで採用したAPIやValidationを機械的に横展開しない。

### Related Work / Verification Status

`glce_source_context(20261214-001106).txt` までのSourceと開発者報告に基づく。Line Geometry / Registry / Manager / Frontend / Sceneの総合静的Reviewを行い、開発者によるBuild、STL Viewerおよび修正後のSample Robotの基本描画成功を確認した。対象Cファイルの複数Build Mode / Deep Validation設定での構文確認は実施済みだが、全モードのClean Build / Link、Failure Injection、全Scene回帰、終了時解放の実機確認は未確認。最終Reviewの局所指摘（Registry ReleaseのResult伝播、Include整理等）の反映は最終Commit後のSourceで確認する。

実装順・残検証・横断整備の正本は `glce_textured_mesh_workplan.md` B-08.B〜E / V-B03とする。追加のArchitecture変更でTextured Mesh着手を遅らせない。


---

## Decision: Untextured Geometryの名称をVertex構成に基づくPoint Normal Geometryへ変更する

**Status:** Accepted / Geometry Vertical Sliceの名称変更・基盤移行実装済み（Scene / Material接続は未完了）  
**Date:** 2026-12-15  
**Scope:** TODO-003 B-08.B / Geometry / Registry / Resource Manager / FrontendのGeometry関連API

### Context / Decision

Lineで採用したGeometry、Registry、Stateful Resource Managerの責務分離をUntextured Mesh側へ展開する際、Geometry自体の名称としてUntexturedを用いる妥当性を再評価した。UntexturedはTextureを使用しない描画・Mesh構成を表す側面が強く、Geometry自身のVertex構成や保持する形状Dataの意味を直接表していない。

- 位置と法線を持つ `point_normal_vertex_t` の非Indexed Triangle Geometryを `point_normal_geometry` とする。RegistryとManagerも `point_normal_geometry_registry` / `point_normal_geometry_resource_manager` とし、対応する型、File、API、呼び出し箇所を整合する。
- GeometryはGPU Rangeと生成要求に応じたOptional Local AABBを所有し、CPU Vertex Arrayを永続保持しない。RegistryのName / ID / Reference Count / Geometry所有、ManagerのRegistry / VBO Manager所有、Frontendの描画統括は先行Decisionに従う。
- Geometryの命名はそのSemanticを表し、Mesh / Material / Shader / 描画の名称とは区別する。既存の `untextured_mesh_t` やShader等を一律に改称する判断ではない。他のGeometryの全面的な命名再編は個別の必要性に応じて検討する。

### Rationale / Consequences

GeometryのIdentityを現在の描画用途に固定しないため、位置・法線という実際のVertex構成に基づく名称を選ぶ。責務やVertex Formatの異なる将来のGeometryを区別しやすくする。先行Decisionで保留した全面的名称再編を開始するものではなく、Point Normal Geometryへの局所改称を確定する。

### Related Work / Verification Status

`glce_source_context(20261214-070321).txt` および `glce_source_context(20261215-001637).txt` でGeometry / Registry / Manager / Frontend関連の移行を確認した。Geometry関連のFrontend基盤まで実装されているが、Scene接続・Phong Material移行・次DecisionのFile Importは未完了。全Build ModeのClean Build / Link、GPU描画、Scene回帰、最終Commit / Mergeはここでは完了認定しない。

---

## Decision: GeometryのFile LoadingをRenderer Frontendへ配置し、新規Resource登録をImportと呼ぶ

**Status:** Accepted / Point Normal Geometryの既存Resource Create実装あり、名称変更・Frontend Import / File Loadingは未実装  
**Date:** 2026-12-15  
**Scope:** TODO-003 B-08.B / Geometry Resource Manager / Renderer Frontend / Resource Acquisition

### Context

2026-12-13のDecisionでFile Loadと完成済みDataのCreate、既存ResourceのAcquire、Releaseを分離した。しかし、File読込の有無は登録するGeometryの種類やRegistryによるLifetime管理とは別の責務であり、File Loadingを個別Resource Managerに含めるとLoaderの有無によってInterfaceが異なる。

### Decision

1. GeometryのFile LoadingはRenderer Frontend側のImport処理で統括する。LoaderはFile Formatの読み込み・解析とCPU Vertex / Index Dataの生成を担当する。Geometry Resource ManagerはLoaderやImport Configに依存せず、完成済みCPU Dataを受けて新規Geometryの生成・GPU Upload・Registry登録を統括する。
2. 管理対象のResourceを新規生成・登録する操作は `resource_create` から `resource_import` へ整理する。Frontend側も名前付きGeometryの取得入口をImportとし、入力方式の分岐は次DecisionのConfigで表現する。Object自身の生成・破棄はCreate / Destroy（Storage契約に応じたDeinitialize）、Registryへの登録はRegister、Fileの読み込みはLoad、既存利用権はAcquire、利用権返却はRelease、存在判定はExistsとして区別する。
3. File由来のFrontend Importは同一Resource Nameが同一Assetを指す契約の下、未登録ならLoad・新規Import、登録済みなら既存Resourceの要求適合を確認してAcquireする。再読込しない。必要なLocal AABBを持たない既存Geometryには後付け生成やReference Count増加を行わずBAD_OPERATIONとする。具体的な既存Bounds確認のAPI／実装経路は接続時に決める。
4. 完成済みVertex / Index由来のImportは新規登録のみ。同名登録済みならBAD_OPERATIONとし、既存Data、Reference Count、Outputを変更しない。ManagerのImportは新規登録のみであり、File由来の既存Resource再利用はFrontend側で明示的に分岐する。Exists自体は利用権を取得しない。
5. File Loaderの出力CPU Dataは一時Resourceであり、正常なUpload / Register後にFrontend Import処理のOwnerが解放する。回復可能な途中失敗時はOwnershipに従ってRollbackし、DATA_CORRUPTED確定後のFail-stopは維持する。SceneからのLocal Bounds生成要求、FrontendのMesh Assembly / Draw / Rollback責務も維持する。

### Rationale / Considered Alternatives

File LoadをManagerへ組み込む方式では、ResourceのLifetime管理にFile取得方法の差が入り込む。完成済みCPU DataをManagerの入口に揃えることで、Fileを伴わないGeometryにも同じ操作契約を適用しやすくし、Loaderに依存する必要がなくなる。Createの語はObjectの構築には自然だが、名前付きResourceを管理系へ取り込み登録する意図はImportの方が明確である。

FrontendでFileとVertexの取得入口を別々に公開する方式ではなく、型付きConfigで入力方式を表現し一つのImport入口へ集約する。これは2026-12-13のLoad / Createの**外部API名称と責務配置**を更新する判断であり、File共有、Data由来の重複拒否、Acquire / Releaseの契約を変更しない。

### Consequences / Verification Status

Point Normal Geometryを最初の適用対象とする。既存LineのCreate系APIは実装済みの履歴・現状として維持し、他Geometryへの展開・既存名称の整合はB-08内で進める。Material / Texture / Fontおよび非Registry経路の具体的なImport Interfaceを一律に確定するものではない。

最新SnapshotではPoint Normal Geometry Managerの `resource_create` と対応Frontend Create / Acquireは実装されている。新名称・File Loading・FrontendのConfigによる分岐・Scene接続は次工程とする。詳細な実施順と検証は `glce_textured_mesh_workplan.md` B-08を正本とする。

---

## Decision: GeometryごとのResource Import Configを独立Moduleとし、Frontend Importの入力経路を統一する

**Status:** Accepted / Point Normal Geometry Import Config実装・局所Review完了、Frontendへの接続は未実装  
**Date:** 2026-12-15  
**Scope:** TODO-003 B-08.B / Resource Pipeline / Import Config / ApplicationからのHeader境界

### Context / Decision

File由来と完成済みVertex由来の入力では必要なDataが異なる一方、いずれもGeometry Resourceを取り込むというFrontend Operationは共通である。取得方法ごとにFrontend APIを増やさず、入力方式をConfigに集約する。

- Config型はGeometryごとに設ける。汎用の `void*` Payloadや全Geometry共通の可変型Configを採用しない。Point Normal Geometryでは `point_normal_geometry_import_config_t` を使用する。
- ConfigはRenderer Frontend内の一時的なhelperではなく、`resources/pipelines/import_configs` の独立Moduleとする。公開Headerは `glce/include/engine/systems/renderer/resources/pipelines/import_configs/`、実装とInternal Headerは対応する `glce/engine/` 以下に配置する。共通Resultと入力方式のenumは `pipelines/core/resource_pipeline_types.h` の `resource_pipeline_result_t` / `resource_import_source_t` を使用する。
- Application向けHeaderはConfigの前方宣言とConstructor / Destroy / Validatorを公開する。構造体定義は `point_normal_geometry_import_config_internal.h` に置く。Engine内部ではFrontendが内部表現を直接参照できるようにし、Config fieldを取得するためだけのGetterを追加しない。Applicationからは内部表現を隠蔽する。Configの構築・破棄はConfig Moduleの責務とする。
- APIは `point_normal_geometry_import_config_create_for_file_import()` / `point_normal_geometry_import_config_create_for_vertex_import()` / `point_normal_geometry_import_config_destroy()` / `point_normal_geometry_import_config_is_valid()` とする。Constructorは完成したConfigのみをOutputへCommitする。
- 内部表現は `RESOURCE_IMPORT_SOURCE_FILE` / `RESOURCE_IMPORT_SOURCE_VERTICES` をtagとするTagged Union。本体にResource NameとLocal AABB生成要求を持ち、File側は完成済みFull Path、Vertex側は頂点配列へのconst pointerとCountを持つ。Frontend ImportはConfigのtagで処理を切り分ける。

### Ownership / Lifetime

- Config本体はGeneral Allocatorで確保され、生成したCallerが所有しDestroyする。Frontend ImportはConfigを借用し、消費・所有権移転するOperationとしない。
- Resource NameおよびFile Full PathはConfigが所有する `choco_string_t` の独立したコピーとする。File Constructorは `fs_path_create()` でPath ComponentからFull Pathを構築し、その文字列をConfigにコピーした後、一時FS Pathを解放する。Fileの読み込み自体はConstructorの責務ではない。
- Vertex配列はCallerからのborrowとし、Configはコピー・解放しない。CallerはConfigのLifetime中、必要なVertex配列のLifetimeを維持する。Countと生成Optionは値として保持する。
- ConfigのCanonical Validatorは自身のAllocation Validity、tagとactive member、Owned Childの存在・関係およびChild Validatorへの委譲、Borrowed Vertexのpointer / countの構造条件を扱う。Choco String自身のAllocation Validityは将来 `choco_string_is_valid()` 内へ移すため親でAllocator queryを追加しない（TODO-025 V2）。
- Resource Nameとして空文字列を許容するか否かはRegistry側のSemantic ResponsibilityとしConfigでは重複検査しない。Triangle Topology、Upload Size等のGeometry固有条件もGeometry側へ委譲する。成功済みの `fs_path_create()` のContractを後続のFull Path取得で信頼し、同じ成立条件を再認証するための追加チェックは行わない。既存Validation Policyを適用する局所判断であり、一般のError Handlingを省略する規則ではない。

### Rationale / Consequences

型付きConfigとtagによって入力方式ごとのData構造を明確にし、Frontendの公開Import入口を単純化できる。内部表現をEngine内部で共有できるためGetter群が不要となり、ApplicationはConfig lifecycle APIだけに依存できる。File PathとNameはCallerの一時文字列に依存せず保持し、Vertex配列は大きなDataを無用に複製しない。Resource ManagerはConfigを認識せず、完成済みDataのみを受け取る責務を維持する。

### Related Work / Verification Status

`glce_source_context(20261215-001637).txt` と修正版 `貼り付けたテキスト（1）(20261215-003502).txt` を照合した。File Constructorの回復可能な失敗時に一時FS Pathが残る問題を修正し、Canonical Validatorに自身のAllocation Validity、Owned ChildのValidatorとAlias検査を追加した。抽出した対象Moduleと依存ModuleをGCCでDEBUG / RELEASE / TESTについてコンパイル・リンクし、両Constructorの正常生成・破棄、Nameコピー、Vertex borrow、不正拡張子およびName生成時にNO_MEMORYを返すFailure Injectionを確認した。修正後はこの失敗経路でGeneral Allocatorの未解放Sizeが0であることを確認済み。全Failure Path・全体Clean Build / Link・GPU描画・Scene回帰は未確認。Frontend ImportのConfig消費経路とFile Loadingは次工程とする。


---

## Decision: Phong Material RegistryをRenderer Frontendが直接所有し、型別Import Configを導入する

**Status:** Accepted / Ownership移管・Import Config実装、局所Review完了。Mesh取得APIへの接続は未実装  
**Date:** 2026-12-16  
**Scope:** TODO-003 B-08.B / Phong Material / Registry / Import Config / Renderer Frontend

### Context / Decision

Geometry Resource ManagerはGeometryのRegistry・Backing GPU Buffer Managerを結び付け、CPU DataからGPU Geometryを生成・登録・解放する責務を持つ。一方、Phong Materialは完成済みのCPU Valueであり、Registryに値をコピーして登録する。Registryのみを所有し登録・Acquire・Releaseを中継するStateful Managerを新設しても、独立したResource生成・Storage管理の責務を持たない。

- Phong Material RegistryはRenderer Frontendの直接Ownerとし、集約型 `resource_registries_t` から分離する。FrontendのCreate / Deinitialize / 失敗時Rollback / Canonical Validator / Draw時Material取得を直接Registryへ接続する。Registry自身がName / ID / Reference Count / Material Valueを管理する。
- `phong_material_resource_manager_t` を新設しない。旧Phong Material Pipeline / Resource Managerの残存Source / Header / Includeは新しい取得経路への移行時に除去する。File LoadingはFrontend DomainのMesh Resource OperationsがLoaderに委譲し、完成済みMaterialをRegistryへRegisterする。Registry APIの厳格な登録契約と `void` Deinitializeを変更しない。Texture Manager等の残設計は個別に判断する。
- `resources/pipelines/import_configs/phong_material_import_config` を独立Moduleとして導入する。`RESOURCE_IMPORT_SOURCE_FILE` / `RESOURCE_IMPORT_SOURCE_MATERIAL` のTagged Unionとし、`phong_material_import_config_create_for_file_import()` / `phong_material_import_config_create_for_material_import()` / Destroy / Canonical Validatorを設ける。Public HeaderではOpaque、内部表現は対応Internal Headerから参照する。
- ConfigはResource NameとFile Full Pathを独立所有し、Material入力は値コピーする。CallerがConfigのLifetimeを管理し、Importは借用する。File Path構築の一時Resourceは解放する。Mesh取得経路によってConfig所有権は移転しない。
- Material Constructorは全Build Modeで `phong_material_is_valid(material_)` をChecked Preconditionとして実行し、不正値はAllocation前にINVALID_ARGUMENTで拒否する。Material値のCanonical ValidityはConfig Validatorにも含める。Material Constructorは検証済み値のコピーなのでResult Validationを実行しない。File ConstructorのResult ValidationとDestroyのPrecondition Canonical ValidationはDEBUG / TESTで実行する。これは局所的なOperationごとの判断であり、他ConstructorのPostconditionを一律省略する方針ではない。
- Recoverable Failure時は取得済みの一時ResourceだけをRollbackし、DATA_CORRUPTED確定後はFail-stopする。RegistryのSemantic Validationを上位で機械的に重複実施しない。

### Rationale / Supersession

2026-12-13「Resource PipelineをStateful Resource Managerへ再構成し、描画実行とResource管理を分離する」のうちPhong Material ManagerによるRegistry所有を、Frontendによる直接所有へ置き換える。Geometry Managerの責務、MaterialのMesh非依存性と複数Shaderからの共有、Registryの存廃に関する後続検討は維持する。

### Related Work / Verification Status

`glce_source_context(20261216-000432).txt` でFrontendの直接所有、Create / Deinitialize / Validator / Drawの参照先、ConfigのInternal Header / API / Checked Precondition / Ownershipを確認した。開発者からStep 1 / 2の修正報告とCommitする旨の発言がある。実際のCommit結果は未確認。旧Material取得Moduleの残存とGeometryのみを取得する現行Untextured Mesh Importは移行途中であり、新しいMesh単位のGeometry / Material取得経路は未実装。追加Clean Build / GPU実行 / Failure Injectionは未確認。

---

## Decision: Scene向けResource取得をMesh単位へ集約し、同名Resourceは暗黙Acquireする

**Status:** Accepted / Implementation Pending（Geometry単独のConfig対応Import / File Loadingは実装済み）  
**Date:** 2026-12-16  
**Scope:** TODO-003 B-08.B / Mesh Resource Operations / Geometry / Material / Scene / Model Framework

### Context / Decision

Scene / Model Frameworkの通常用途では、描画可能なMeshを得ることが目的であり、GeometryとMaterialを別々に操作して組合せ・利用権の管理・部分失敗RollbackをCallerへ委ねるのは不便である。一方、GeometryとMaterialは異なるResource Identity / Lifetimeを持ち、複数Mesh間で独立して共有できる必要がある。

- Untextured MeshのImportはPoint Normal Geometry Import ConfigとPhong Material Import Configを受け、Geometry IDとMaterial IDの両方を取得してMesh ValueをOutputへCommitする。取得用Private Helperは個々のResourceに分け、Public APIは組合せと失敗時の取得権管理を統括する。
- Mesh単位のImport / Acquire / ReleaseをScene / Model Frameworkの入口とする。Mesh自身のRegistry、Mesh用Reference Count、GeometryとMaterialを一つのIDに固定するResourceは新設しない。両ResourceのAuthorityはそれぞれのManager / Registryに残す。
- Mesh Importでは、各Resource Nameについて未登録なら入力方式に従いFile Load / Geometry Import / Material Register、登録済みなら暗黙にAcquireする。両方・片方・どちらも未登録のいずれでも、必要な処理が成功すればSUCCESSとする。FILE / VERTICES / MATERIALによってCache Hitの扱いを変えない。同じResource Nameは同じAssetを指す契約であり、登録済みAssetを上書きしない。初回生成に成功したResourceの生成Optionを維持する。
- 下位のGeometry Managerの新規 `resource_import` とRegistryの `register` は重複登録をBAD_OPERATIONとする厳格なOperationのままにする。暗黙AcquireはMesh Resource OperationsのOrchestrationで実現し、下位Import / RegisterにCreate-on-miss付きAcquireの意味を混在させない。登録状態の判定は分岐に必要な範囲で行い、既存のSemantic Ownerによる検査を単に先取りするためのExists / AABB検査を増設しない。
- Optional Local AABBの生成要求は未登録Resourceを生成する際に使用する。登録済みResourceのAABB適合確認をImport / Acquireの条件とせず、必要なときにLocal AABB Getterを使用し、未生成時はGetter固有の契約によって扱う。既存Resourceへの後付け生成は行わない。
- 両Resourceの取得に成功するまでMesh Outputを変更しない。回復可能な途中失敗時には今回取得した利用権だけをReleaseしてRollbackする（新規取得とCache Hitを区別せず、今回取得したRightを返却する）。DATA_CORRUPTED確定後は通常Rollback / Cleanupを停止する。Mesh Releaseでは取得した両Rightを返却する。具体的なRelease順序・途中失敗の契約、公開Signatureおよび既存Callerの移行は実装前に局所設計する。最終Releaseで破棄されたResourceを復元できるというAtomic Release保証は先行確定しない。

### Supersession / Verification Status

2026-12-13〜15のDecisionのうちFrontendでFile由来だけ暗黙Acquireする区別、Vertex由来Frontend Importの重複名BAD_OPERATION、Bounds要求適合を取得時に判定する案を上記のMesh Import契約で置き換える。下位新規登録Operationの厳格性、名前のRegistry所有、Optional Bounds、File Loadingと完成済みData入力の分離は維持する。現行 `renderer_frontend_untextured_mesh_import()` はGeometry ConfigのFILE / VERTICES分岐とLoader出力解放を実装済みだが、Material Config接続・両Resourceの暗黙Acquire・全体Commit / Rollbackは未実装。関連Scene / Model Frameworkの整合・Build / 描画・Failure Injectionは未確認。Frontend分割を先行し、新しいMesh Resource Operationsへ実装する。

---

## Decision: Renderer Frontend DomainをOwnership RootとStateless Operation Moduleへ分割する

**Status:** Accepted / Implementation Pending  
**Date:** 2026-12-16  
**Scope:** TODO-003 B-08.F / Renderer Frontend / Mesh Resource Operations / Mesh Renderers / Header Boundary

### Context / Decision

最新SourceのRenderer Frontend実装は約4,400行で、Public API 44個 / Private関数36個を含む。Textured Mesh等の追加前に、Resource操作・描画実行・Resource構築・Frontend Lifecycleの実装責務を分離する。Stateの所有単位とOperationの実装単位は別に決める。

- `renderer_frontend_t` をBackend Context、各Resource Manager / Registry / GPU Buffer Manager、Render Resource、DiagnosticsのOwnership Rootとして維持する。既存の共有・独立Instance構成は変更しない。Public HeaderではOpaque Type、実装側 `renderer_frontend/internal/renderer_frontend_internal.h` で内部表現を定義し、IncludeをFrontend Domain内に限定する。
- `renderer_frontend/mesh_resource_operations/` を設け、Mesh種ごとのImport / Acquire / Release / Resource Queryを公開する。Mesh Assemblyと取得権Rollbackを担当する。Font Import / ReleaseはUI Text Meshに付随するOperationとして `ui_text_mesh_resource_operations` に置く。Font専用Operations Moduleは新設しない。Font利用権とMesh / GPU RangeのLifetimeは独立したままとする。
- `renderer_frontend/mesh_renderers/` を設け、Mesh種ごとのDraw / Render UpdateとShader / VAO構築・終了・Canonical Validation・Attribute設定を担当させる。Point / UI TextではStatic / Dynamicで共通Shaderと独立VAOを維持し、同じ描画系列のModuleに置く。FrontendがResource生成・終了順序、Ownership Commit、Rollbackを統括する。これらの内部Lifecycle Helperには必要に応じて既存の構築途中のResource引数を使用し、未完成Frontend全体を引数にすることを強制しない。
- 両Operation Moduleは独立State / Contextを所有しない（Stateless）。通常のOperationは `renderer_frontend_t*` 等でFrontendを借用し、FrontendのResourceを操作する。純粋関数やThread-safeであることは意味しない。Mesh固有ContextへのResource Pointerの詰め直し、単純な一対一のFacade API、Mesh Pipelineを新設しない。Frontend DomainのPublic API Prefix `renderer_frontend_` は維持する。
- Mesh Resource Operationsの公開Headerは既存のInclude Treeに、Mesh RenderersのHeaderはFrontend Domain内部に置く。Application / SceneはResource Operationsで描画対象を準備し、Render Packet経由で描画を依頼する。Frontend自身はCreate / Deinitialize、Frame Lifecycle、Packet描画統括、Diagnostics、Canonical Validatorを担う。既存Framebuffer制御等の公開範囲はFrame Lifecycleへの移管時に整理する。

### Rationale / Consequences

独立したMesh Renderer Instanceを作ると、Static / Dynamic間のShader共有、描画経路間のManager / Registry共有をかえって複雑化させる。Domain全体をEncapsulation単位とする2026-12-09の方針を具体化し、既存Ownershipを保存した状態でSource / APIの肥大化を抑える。Shader / VAOの実装責務移管とResource所有権移管を混同しない。Lifecycle・Validation・失敗処理の既存Policyは維持し、単なるModule分割を理由に追加の重複検査を導入しない。

### Implementation / Verification Status

`glce_source_context(20261216-000432).txt` を静的確認し、分割方針を合意。新規Module / Internal Header / Caller変更は未実装。B-08.Fを先行し、B-08.Bの残りのMesh取得実装へ戻る。実際のDirectory / Header / API接続、全経路Regressionは実装時に確認する。

---

## Decision: Sceneからの描画をRender Packetへ統一し、FrontendにFrame Lifecycleを設ける

**Status:** Accepted / Implementation Pending  
**Date:** 2026-12-16  
**Scope:** TODO-003 B-08.F / Render Packet / Renderer Frontend / Application / Dynamic Point / Static and Dynamic UI Text

### Context / Decision

現行Render PacketはLine / Static Point / UI / Untextured Meshのみ対応しており、test_sceneのDynamic PointおよびStatic / Dynamic UI Textは直接Drawする。SceneがDynamic VBO Reset、描画系列ごとのRender Update、Blend等を直接操作する経路が残るため、Frontend分割だけではPublic APIとFrame境界が十分に整理されない。

- Render PacketをDynamic Point Mesh、Static UI Text Mesh、Dynamic UI Text Meshへ拡張し、Sceneからの描画実行入口を `renderer_frontend_draw_packet()` に統一する。既存Mesh ValueとModel MatrixをPacketへ格納する。PacketはMesh利用権を追加取得せず、Raw Vertex Data / Import Config / Resource生成処理を格納しない。Sceneが必要なResourceを準備・所有し、Draw完了まで有効なResource / GPU Rangeを維持する。
- 各Mesh RendererのDraw / Render Updateは内部APIとする。Packet経由で描画系列に必要な描画設定（View / Projection / Light等）を渡し、FrontendがMesh Rendererへ適用する方向とする。既存の描画系列単位で独立したView / Projectionを維持し、設定の具体型・格納単位、描画順、Blend / Depth Stateの適用・復元等は既存描画を保つよう実装前に設計する。Render Pass全面導入は行わない。
- `renderer_frontend_begin_frame()` / `renderer_frontend_end_frame()` を設ける。Begin FrameでDynamic Point / Dynamic UI TextのLinear VBOをResetし、Frame内のImport開始前に有効領域を準備する。SceneからのVBO Reset直接操作を廃止し、PacketのDraw途中や各Draw Packet実行ごとにResetしない。Static VBOとUI Textの初期化済み共通EBOはResetしない。Reset後に旧Dynamic Range / Packetを再使用しない。
- ApplicationはFrame全体の統括者となる。現行 `application_frame_state_begin_frame()` はApplicationのEvent Flag Resetに留め、Rendererへの依存を持たせない。ApplicationのLoopでこの処理を実行し、Event Update / Diagnostics等によるFrame情報確定後かつSceneによるDynamic Import前にRenderer Begin Frameを呼ぶ。Scene Update / Resource準備 / Packet構築 / Drawの後にRenderer End Frame、次にPlatform SystemのSwap Buffers、最後にFrame Pacingを行う。Frame内で複数Packetを描画してもBegin / EndはFrame単位とする。
- Framebuffer Clear / Viewport / Depth Test / Blendの初期設定はBegin Frameに集約する余地があるが、具体Config・責務・API Resultは現行描画との整合を実装時に確認する。End Frameは現行GL33で実処理が必要な範囲に限定し、境界のためだけにGPU Sync / glFinishや新規エラー処理を追加しない。Swap Buffers / Window / Frame TimingはRendererに移管しない。

### Rationale / Verification Status

Application / SceneにResource操作、描画内容構築、描画依頼という明確な境界を提供する。Static / DynamicのAllocation Policy、Shader共有、Font Right・Storage Lifetime、共通EBO不変など既存契約を維持する。Render PacketのFrame AllocatorはCPU Packet Storageに限定され、Dynamic VBO Resetと同一のStorage解放ではない。GPU同期方式、Render Pass、Text一時GeometryのAllocator変更、Mesh型統合は別途検討する。

`glce_source_context(20261216-000432).txt` のRender Packet / application_run / application_frame_state / test_sceneの描画順・Reset位置を静的確認した。採用方針は確定したが、追加Packet経路、Frame API、Scene移行、描画順・Blend / Depth・Resize・複数Frame・Scene切替の回帰は未実装 / 未検証。TODO-076 D-05 / I-05のPacket統合部分をTODO-003 B-08.Fで先行実施する。Text固有の残Architecture / 包括検証はTODO-076に維持する。

---

## Decision: Renderer FrontendからRender Resource構造体を廃止し、ShaderとVAOのOwnershipを分離する

**Status:** Accepted / Implementation Pending（Static Point Resource管理基盤は実装済み、Frontendは移行途中）  
**Date:** 2026-12-18  
**Scope:** TODO-003 B-08.F / B-08.C / Renderer Frontend / Shader / VAO Ownership

### Context / Decision

従来の `*_render_resource_t` はShaderとVAOをMesh系列単位で束ねていた。Point MeshおよびUI Text MeshではStatic / DynamicがShaderを共有し、VAO / VBO・Allocation Lifetimeは独立する。ShaderとVAOを同じ構造体に含めると、共有Shaderを持つ異なる経路を一つの構造体に固定するか、借用Pointerを再配置するための構造を追加する必要が生じる。

- Renderer FrontendをOwnership Rootとして維持し、`*_render_resource_t` を廃止する。Backend Context、Frontendが直接所有するResource Manager / Registry / GPU Buffer Manager、Shader、VAO、Diagnosticsを `renderer_frontend_t` の内部Fieldとして型・責務別に配置する。単なるPointerの束ね直しのための中間構造体は設けない。
- Point Meshは単一の `point_mesh_shader_t` をFrontendが所有し、Static / DynamicのVAOは独立Fieldとする。UI Text Meshも同じ共有原則を維持する。ShaderとVAOの生成・破棄を分離し、共有Shaderは一度だけ生成・破棄する。ShaderがProgramを所有する契約は変更しない。
- Geometry Resource ManagerによるRegistryとBacking VBO / EBO Managerの所有、各GPU Buffer ManagerによるStorageの所有、Phong Material RegistryのFrontend直接所有は維持する。Flatteningを理由にManagerが所有するChildをFrontendへ移管しない。
- 公開Frontend TypeのOpaque性とDomain限定Internal Headerを維持する。Field数の増加は許容し、責務のないGroupingを理由に追加AllocationやBorrow Contextを導入しない。

### Rationale / Supersession

Shader共有と描画経路別VAOのLifetimeを独立して表現でき、所有対象と直接Ownerが明確になる。2026-12-01の「VAOのOwnershipをShaderからRenderer Frontend配下のRender Resourceへ移管する」、2026-12-06の「EBOとVAOの関連付けはRender Resource初期化時に確立する」、2026-12-09〜10のFrontend Ownership移管、および2026-12-16のFrontend Domain分割のうち、Render Resource構造体によるShader / VAOの所有・Groupingだけを置き換える。Shader / VAOの分離、VAOへの描画用EBO関連付け、Storage Bindingと描画Bindingの分離、既存の共有 / 独立Instance構成は維持する。

### Implementation / Verification Status

最新Baselineは `glce_source_context(20261218-034528).txt`。Static Point Geometry / Registry / Import Config / Resource Manager / Mesh Resource Operationは実装済みで、Frontend接続は途中。Static / Dynamic Pointの描画を一時無効化し、開発者がBuild・実行可能と報告した中間状態をBaselineとする。新構造での描画、Lifecycle、Rollback、Validatorは未確認。今回のDecisionは設計合意であり、Render Resource廃止の実装完了を示さない。

---

## Decision: Renderer FrontendのLifecycle HelperをResource型別に再構成し、Mesh操作・描画ModuleをStatelessに維持する

**Status:** Accepted / Implementation Pending  
**Date:** 2026-12-18  
**Scope:** TODO-003 B-08.F / Renderer Frontend Lifecycle / Mesh Resource Operations / Mesh Renderers

### Context / Decision

Mesh単位のRender Resource生成HelperはShaderとVAOのLifecycleを結合し、共有Shaderを自然に扱えない。内部Ownershipのフラット化に合わせ、生成・終了処理の分類軸を操作Moduleとは分離する。

- Frontend内のPrivate HelperをResource Managers、Resource Registries、GPU Buffer Managers、Shaders、VAOs（Attribute設定を含む）、Validation、Diagnostics等の責務別に整理する。具体的なHelper名・分割粒度・生成順は実際の依存関係と既存API契約に基づき決定する。FrontendはOwnership Commit、部分成功時Rollback、正常終了を統括する。DATA_CORRUPTED確定後のFail-stopは既存Policyに従う。
- Mesh Resource OperationsはImport / Acquire / Release / QueryとMesh Assemblyを、Mesh RenderersはDraw / Render Updateを担当するStateless Moduleのままとする。通常操作はFrontendを借用する。Resource Manager・Shader・VAO等のPointerをBorrowして格納するだけのStateful Operation Instanceは設けない。
- Point / UI TextのStatic / Dynamicで描画系列を共通化する方針は維持する。Shader / VAO構築・終了・Validatorの分類はFrontendの型別Lifecycle Helper側へ変更し、各RendererのDraw / Render Update責務と分離する。
- 既存のMesh取得・暗黙Acquire・部分取得RightのRollback・Release Preflight・Semantic Owner・Optional Local AABBの契約は変更しない。公開API Prefixと必要な公開境界の整合は移行時に確認する。

### Rationale / Supersession

StateとOwnershipを持つ主体はFrontendであり、操作Moduleに借用Stateを重複保持する価値はない。Mesh単位のVertical Sliceと型別Lifecycle管理を両立させる。2026-12-16のFrontend Domain分割Decisionのうち、Mesh RendererがShader / VAO構築・終了・Validator・Attribute設定を担当する方針を更新する。Stateless、Domain Encapsulation、Mesh固有Contextを導入しない方針は維持する。

### Implementation / Verification Status

最新BaselineでLine / UntexturedのMesh Resource Operations / Mesh Renderers、Static PointのResource OperationおよびInternal Headerは存在する。新しいHelper分類とLifecycle追従は未完了。まずStatic Point・Line・Untexturedの新構造での描画と終了を成立させる。Dynamic Pointは一時無効化、UI / UI Textは必要に応じて無効化する。Render Packet拡張・Frame Lifecycleの2026-12-16合意は削除せず、現在の描画復旧Scopeから後続工程へ移管する。詳細実行順は `glce_textured_mesh_workplan.md` B-08.F / C、全体優先順位は `glce_todo.md` を参照する。

---

## Decision: Renderer Frontend Configを利用対象別に構成し、汎用GeometryはByte容量・UI TextはGlyph容量で指定する

**Status:** Accepted / Implementation Pending（UI Textの共有EBO容量決定の詳細は保留）  
**Date:** 2026-12-18  
**Scope:** TODO-003 B-08.F / B-08.C〜E / Renderer Frontend Config / GPU Buffer Capacity

### Context / Decision

旧 `renderer_registry_config_t` / `renderer_gpu_buffer_config_t` は内部Storageの分類で設定を分けており、Applicationが一つのMesh系列を設定する際に複数のConfigを触る必要があった。初期の論理容量設計ではLine数・点数・三角形数をByte Sizeへ換算する。Vertex Capacityへの統一も検討したが、組み込み用途でのメモリ予算の明確性、Vertex Format変更時の設定の安定性、Indexed GeometryのVBO / EBO独立性を重視してByte単位を採用する。

- `renderer_frontend/core/renderer_frontend_config.h` を設け、利用者向けのConfig定義をFrontend公開操作から分離する。ConfigはLine / Static Point / Dynamic Point / Untextured / UI / UI Text等の利用対象別に構成し、Texture / Font / Material Resourceの設定を独立させる。内部Resource種別別HelperにはFrontendが必要な下位Configを組み立てて渡す。下位ManagerのHeader・Config型をApplicationに直接公開することを目的としない。
- 同一契約のFrontend Config型を共通化する。`renderer_static_geometry_config_t`（Line / Static Point / Point Normal）には `vbo_capacity_bytes`、`max_geometry_count`、`max_allocation_count`。`renderer_dynamic_geometry_config_t`（Dynamic Point）には `vbo_capacity_bytes`。`renderer_static_indexed_geometry_config_t`（UI / 将来Textured候補）には `vbo_capacity_bytes`、`ebo_capacity_bytes`、`max_geometry_count`、`max_allocation_count` を持たせる。Indexed Geometryの固有契約・Allocation数の具体適用は各Slice移行時に確認する。
- 汎用GeometryのVBO/EBO容量をByte単位とし、Primitive数 / Vertex数の容量換算を廃止する。Geometry ManagerのConfig・GPU Buffer容量計算・Application設定を追従させる。既存の意図したBuffer容量を移行時にByte数へ換算し、Static Pointの誤った2頂点分の算定は引き継がない。GeometryのTopology・有効Vertex数の制約はGeometry側に維持する。Buffer容量の端数だけを理由とする追加制約は導入せず、既存Allocator / Alignment / Backendの契約に従う。
- UI Textは用途特化型であり、`renderer_ui_text_config_t` の `static_glyph_capacity`、`static_max_allocation_count`、`dynamic_glyph_capacity` を論理容量・管理設定として保持する。現行の固定Glyph（4 Vertex / 6 U16 Local Index）を前提に、Frontend等の適切なOwnerが checked arithmetic で必要Byte数を導出する。Font Registry設定はUI Text描画容量と独立させる。Static / DynamicでShader・不変の共有EBOを共有し、VBO / VAOを独立させる。
- `renderer_frontend_config_t` は `line` / `static_point` / `dynamic_point` / `untextured` / `ui` / `ui_text` および独立の `texture` / `font` / `material` 設定を持つ構成を採用する。具体的なRegistry用Config型名・Field名は移行時に局所整合する。
- 共有EBOの確保容量と有効Index列を区別する。未初期化領域をDrawで参照しない。現行は両Glyph容量の最大値から共通EBOを導出する方式。将来候補として `max_glyph_count_per_draw` の独立設定や分割Drawがあるが、今回確定せず既存のU16表現・Base Vertex・有効Range契約を維持する。UI Text移行時に再評価する。
- DiagnosticsでByte容量、使用量、必要に応じ描画要素への換算を提供する。Configの設定単位と観測単位を混同しない。Diagnostics全体の整理は後続工程で実施し、現段階では既存参照の整合または一時無効化に留める。

### Rationale / Supersession

内部Field / Lifecycle HelperはResource型別、公開Configは利用対象別にすることで、実装責務の理解と利用者の設定のしやすさを両立する。同じ契約だけを共通化し、UI Textまで無理にByte指定に統一しない。2026-12-09〜10のFrontend Config集約Decisionのうち、Registry / GPU Buffer別分類と汎用Geometryの論理Primitive Capacity指定を置き換える。UI Textの既存Glyph容量、Geometry固有のSemantic Owner、BackendへのByte Size / Alignment / Usageの責務分離は維持する。

### Implementation / Verification Status

最新Baselineでは旧ConfigおよびLine数 / Point容量 / Triangle数を用いた計算が残る。最初にLine / Static Point / Point Normal Resource ManagerのByte容量仕様を変更し、Frontend Config・Application設定と整合させる。UI / UI Textの新Configは構成を合意したが、完全移行とEBO詳細は後続工程で実施する。新ConfigによるBuild / 描画・容量境界・終了時解放・Failure Injectionは未確認。文書更新ではSource変更・Build / Runtime・Commitの実行を行っていない。

---

## Decision: Static / Dynamic Point Geometryを独立させ、管理責務のないDynamic Resource Managerは設けない

**Status:** Accepted / Implemented（開発者基本描画確認済み）
**Date:** 2026-12-19
**Scope:** TODO-003 B-08.C / B-08.F / Point Geometry / Resource Ownership

### Context / Decision

Static / DynamicでVertex Layout、Shader、AABB算出処理は共通するが、GPU RangeのLifetime、Resource Identity、取得・破棄契約が異なる。上位の使いやすさと内部構造の理解しやすさを優先し、Geometry型と実装を分離する。

- Static Pointは `static_point_geometry_resource_manager` がRegistryとRange方式のGPU Buffer Managerを直接所有する。Registryは名前・Reference Count・Geometry ID / Objectを管理する。GeometryはVBO Rangeおよび要求されたOptional Local AABBを保持し、最終Releaseで対応RangeとCPU Objectを破棄する。CPU Vertex Arrayは永続所有しない。
- Dynamic Pointは `dynamic_point_geometry_t` を独立したOpaque型とし、名前、Registry、Geometry ID、Reference Countを設けない。Vertex Count、Byte Offset、Optional Local AABBを管理し、完成済みPoint Vertex Arrayを借用して `dynamic_point_geometry_create_from_vertices()` で生成する。Vertex Arrayは保持しない。
- 実装中の `dynamic_point_geometry_resource_manager` は廃止する。単一Linear GPU Buffer Managerの所有と下位APIの転送以外に独立した管理責務がなく、Geometry自体の生成はGeometry Moduleで完結するためである。Renderer Frontendが `dynamic_point_vbo_manager` を直接所有・生成・破棄し、Mesh操作・Rendererから利用する。容量・Alignment・Usageの設定はFrontendのHelperで行う。
- 上位APIはMesh系列単位で揃える。Static / Dynamic PointのResource OperationsとMesh Rendererをそれぞれ `point_mesh_resource_operation`、`point_mesh_renderer` に集約する。Shaderは共用、Static / Dynamic VAOとVBOは独立。Static側の名前付きImport / Acquire / Release / Local AABB Getterを維持する。

### Rationale / Supersession

2026-12-13のStateful Resource Manager化のうち「Dynamic Pointに独立Managerを置く」範囲を置き換える。意味のある複数Resource間の整合性やLifetime管理が存在する場合にManagerを用い、単一Resourceの操作を転送するだけのFacadeは必要性を個別評価する。Static側のRegistry / Buffer Managerを組として固定する設計は変更しない。他SliceのManager存廃を一律に確定するDecisionではない。

### Implementation / Verification

Static / DynamicのGeometry、Frontend接続、Shader / VAO、Mesh操作と描画、test_sceneへの接続を実装。開発者が双方の基本描画成功を報告した。包括検証はB-08.E / V-B03 / TODO-014に残す。

---

## Decision: Dynamic Point MeshをDraw Rangeのみの値型として維持し、CPU GeometryとBoundsを生成時に分離する

**Status:** Accepted / Implemented（基本描画確認済み、AABB出力経路の実機検証は未確認）
**Date:** 2026-12-19
**Scope:** TODO-003 B-08.C / Dynamic Point Geometry / Mesh / Scene / Render Packet

### Context / Decision

- `dynamic_point_mesh_t` は従来どおり `draw_range_t range` のみ保持する。MeshにGeometry Pointer、Geometry ID、Optional AABB、AABB可視化用Line Meshを追加しない。
- `renderer_frontend_dynamic_point_mesh_create_from_vertices(frontend, vertices, count, out_mesh, out_local_aabb)` はOptionalなAABB Outputを持つ。NULLならAABBを生成しない。生成要求時はGeometryで算出し、Draw RangeとLocal AABBを一時値に取得、CPU Geometryを破棄した後に出力をCommitする。Byte OffsetはVertex Strideで割り、Draw Range Firstを頂点単位にする。
- CPU GeometryはOpaqueでGeneral Allocatorから取得する。当面はOptional `aabb_3d_t*` を所有し、正常な破棄ではCPU側だけを解放する。GPU RangeはResetまで有効で、MeshにDestroy / ReleaseやGeometry Getterを追加しない。DATA_CORRUPTED確定後のFail-stopは既存Policyに従う。
- Sceneが必要なら返却されたAABBを独立した値として管理し、可視化は別のLine Meshとして扱う。PointとLineの意味的関係はSceneの責務であり、Mesh / Rendererに関連を持たせない。将来のRender PacketにもMeshごとに描画要求を格納する。現行のDynamic Point描画は直接Drawであり、Packet拡張は未実装。
- 現行test_sceneはFrameごとにScene所有の固定長CPU点群配列を更新し、Dynamic Point VBOを一度Resetして複数Meshを生成・描画する。Reset前のDraw Rangeは以後使用しない。

### Rationale

CPU Geometryの生存期間とGPU上の描画範囲のLifetimeを分ければ、Sceneに一時Objectの破棄責務や所有権の重複を持ち込まず、描画Packetへ値として渡せる。Optionalな空間情報とその可視化を描画Meshに混在させない。Opaque性は将来Vertex保持方式等を変更する可能性に備えて維持する。

---

## Decision: Dynamic GeometryのCPU一時AllocationはGeneral Allocatorを維持し、Frame Allocator移行とBounds値保持を後続へ分離する

**Status:** Accepted / Deferred（現行General Allocator方式は実装済み）
**Date:** 2026-12-19
**Scope:** Geometry Storage / Frame Allocator / TODO-003 B-08.E / TODO-014

- 当面はStatic / Dynamic GeometryともOptional AABBをGeneral Allocatorから個別確保する。後続Refactoringで双方のOpaque型内部を `bool has_local_aabb` と `aabb_3d_t local_aabb` の値保持へ変更し、独立したAABB Allocationを除く。公開Geometryを値型に変更する判断ではない。
- Dynamic GeometryのFrame Allocator利用は今回先行しない。将来的にはRenderer FrontendがFrame Allocatorを明示的に所有し、必要な生成経路にborrowさせる方向とする。Global Singleton化は採用しない。現在Render Packetが所有するFrame Allocatorの契約・Ownerは今回変更しない。
- 導入時はFrame境界、Reset Authority、CPU一時ResourceのLifetime、Allocation Failure、既存Allocatorに応じたValidatorとGPU Rangeの独立Lifetimeを設計する。将来のBounds変更・Allocator移行の具体順序は後続Workで決める。

### Rationale

Renderer FrontendがRenderer SubsystemのFrame処理とResource Lifetimeの統括主体であり、一時StorageのOwnerを明示できる。現在のGeometryはMesh生成処理で完結するため、General Allocatorのままでも描画復旧を妨げない。全経路のAllocator変更による追加Scopeを避ける。

---

## Decision: Point Meshの基本描画復旧を優先し、Frontend全体のConfig・Ownership再構成を延期する

**Status:** Accepted / Point Slice実装・基本描画確認済み / 全体再構成Deferred
**Date:** 2026-12-19
**Scope:** TODO-003 B-08.F / B-08.C / Renderer Frontend Config / Lifecycle

2026-12-18に採用した利用対象別Config / Byte容量化、Render Resource構造体廃止、型別Lifecycle Helperへの全面移行は今回のGateから外す。現行の `renderer_registry_config_t` / `renderer_gpu_buffer_config_t` と論理Capacity指定、Render Resource構造体を維持してStatic / Dynamic Pointを成立させる。Dynamic PointのCapacityは点数を入力し、FrontendのHelperがchecked arithmeticでByte容量へ換算する。

`point_mesh_render_resource_t` は共有Shaderと独立したStatic / Dynamic VAOを保持する。Static Point Resource Manager、Dynamic Point VBO ManagerはFrontendの直接Fieldとし、旧集約構造に再格納しない。Shader / VAOの全面フラット化と全Configの改訂は後続Workに残す。既存のInternal Header、Stateless Operation Module、Lifecycle / Ownership Commit / Rollbackの原則は維持する。

GPU Buffer Status再接続（Line / Static Point / Dynamic Point / Untextured）は後回しにする。既存ManagerのStatus Getterを使用し、取得と表示用Snapshotへの変換を分離する案をB-08.Eに残す。Render Packet拡張・Renderer Begin / End FrameもF-04〜06の後続Scopeとする。

最新照合Sourceは `glce_source_context(20261219-050206).txt`。開発者からStatic / Dynamic Pointの基本描画成功報告がある。Source Contextの対象Moduleを静的に照合したが、追加Build / GPU実行、全Build Mode、全Scene回帰、AABB出力経路、容量境界・Failure Injection、終了時解放、最終Commit / Merge結果、ゴミ掃除後のSourceは未確認。


---

## Decision: UI Geometry自身がVBO / EBO Rangeを所有し、UI Geometry Resource Managerが両Buffer Managerを統括する

**Status:** Accepted / 実装・基本描画確認済み
**Date:** 2026-12-21
**Scope:** TODO-003 B-08.D / UI Geometry / UI Geometry Registry / Renderer Frontend

- UI GeometryをGPU形状Resourceとして扱い、VBO / EBOの両Allocation Descriptor / Draw Rangeを所有させる。Vertex / Index Arrayの永続保持を廃止する。現行UIは固定Quad（4 Vertex / 6 U16 Local Index）、AABBなしとする。
- UI Geometry RegistryはResource Name、Reference Count、Geometryを所有する。UI Geometry Resource ManagerはRegistryとVBO / EBO Managerを所有し、Renderer FrontendがManagerを所有する。最終ReleaseでGeometry Destroyが両Rangeを返す。VAOは対応GPU Buffer ObjectのLifetime内で管理する。
- Geometry Createは完成済みVertex / Index Arrayをborrowし、GPU UploadとRange管理を行う。Index値の線形検査は既存のDeep Validation制御を維持する。

### Rationale

Line / Point Normal / Static Point Geometryと同様、形状Resourceに属するGPU RangeをGeometryに保持することで、RegistryのIdentity / Lifetime管理とGeometryのGPU Range管理の責務を区別する。UIはIndexed DrawingのためVBOとEBOの双方を統括するStateful Managerを設ける実体的な理由がある。描画に不要なCPU Dataを永続保持しない。Sponza等、大規模入力への展開も考慮し、配列走査を一律の常時検査としない。

---

## Decision: Texture Resource Managerを設けず、Texture Pipelineの取得責務をMesh Resource Operationへ移管する

> **Follow-up (2026-12-22):** 2026-12-22 DecisionでBuiltinの具体契約を確定し、Solid Colorの廃止予定を撤回した。専用Managerを設けない方針は変更しない。

**Status:** Accepted / UI Texture経路実装・基本描画確認済み
**Date:** 2026-12-21
**Scope:** TODO-003 B-08.D / B-03〜B-07 / Texture Registry / Mesh Resource Operations

- Texture RegistryをRenderer Frontendが直接所有し、専用Stateful Texture Resource Managerを設けない。旧Texture Pipelineを廃止する。Texture RegistryがName / Reference Count / Texture Resourceの所有とLifetimeを管理する。
- File Loading / 暫定Solid Color生成、Texture Resource Create / Registry Register / AcquireをUI Mesh Resource Operationのprivate helper `texture_import_or_acquire()` が統括する。CPU Pixel Dataを永続保持せず、登録成功時にTexture ResourceのOwnershipをRegistryへ移譲する。回復可能な失敗時は取得済みResource・一時DataをOwnerが解放し、DATA_CORRUPTED確定後は通常Rollbackしない。
- Builtin Texture導入はFrontend直接所有Registryを前提とする。具体的なBuiltin登録・取得契約はB-03〜B-07で決定する。Solid Color生成は暫定経路でありBuiltin置換後に不要な経路を廃止する。
- Font Pipeline / Text Resource Managerの具体構造はUI Text移行時に個別判断する。

### Rationale

Texture RegistryがResource管理の主体であり、独立したGPU Buffer Manager等を合わせて統括する責務がない。Resource Managerを形式的に追加してもRegistryへのFacadeになるだけで、Composition / Rollbackは既存Mesh Resource Operationの責務に適合する。Resource種別を揃えるためだけの階層を追加しない。2026-12-13以降のTexture Resource Manager移行Targetを本Decisionで置き換える。

---

## Decision: Mesh Resource Operationの名前付きResource取得APIをimport_or_acquireへ統一する

**Status:** Accepted / Line・Untextured・Static Point・UI実装済み
**Date:** 2026-12-21
**Scope:** TODO-003 B-08 / Mesh Resource Operations / Import Config

- 上位の名前付きResource取得APIを `renderer_frontend_*_mesh_import_or_acquire()` とする。未登録の構成Resourceは生成・登録し、同名の登録済みResourceは利用権を取得する。既存名の取得では生成元Data / Optionを使用しない。
- 下位のManager resource_importおよびRegistry Registerは新規登録のみとし、重複登録をBAD_OPERATIONとする契約を維持する。acquireは既存Resourceの取得、releaseは利用権解放とする。Config Constructor / Loader / Object Createの名称・責務は変更しない。
- 複数Resourceを構成するMeshは構成ResourceごとのIDと利用権を管理し、全取得後にOutputをCommitする。Mesh自身の独立したRegistryは設けない。回復可能な途中失敗時は今回取得したRightだけをRollbackする。

### Rationale

上位APIは新規Importだけでなく既存ResourceのAcquireも行うため、両経路を名前で明示する。下位の新規登録契約と統合取得契約を混同しない。2026-12-16に採用した統合取得のsemanticsを明確化する名称変更であり、既存のResource IdentityやReference Rightの意味は変更しない。

---

## Decision: Texture取得のprivate helperはVertical Sliceの独立性と一時Dataの解放契約を優先する

> **Follow-up (2026-12-22):** 2026-12-22 DecisionでSolid Color生成を維持する方針に変更した。helper分離とData解放契約は維持する。

**Status:** Accepted / UI Mesh実装済み / Textured Meshは未実装
**Date:** 2026-12-21
**Scope:** Mesh Resource Operations / Texture Import Config / TODO-003

- UI Mesh Resource Operationと将来のTextured Mesh Resource Operationで同等のTexture取得処理が必要になった場合、各自のprivate helperを設けてよい。現段階で共通のPipeline / Facade Moduleを新設しない。
- BMP File Loadと暫定Solid Color生成はそれぞれ `bmp_loader_pixels_destroy()` とGeneral Allocator Free（TEXTURE Memory Tag）でPixel Dataを解放する。解放方法の異なるDataのOwner契約を維持し、Texture Resource Create呼出しが重複することだけを理由に分岐を統合しない。

### Rationale

単なる処理の類似性よりも、Vertical Sliceの独立性と各経路のOwnershipを明確にすることを優先する。将来のTextured Meshで具体的に共有すべき独立責務が現れれば再評価する。Solid Color経路はBuiltin Texture置換後に不要になるため、現段階で恒久的な抽象化を追加しない。

最新照合Sourceは `glce_source_context(20261220-235812).txt`。開発者からUI Meshを含む描画成功報告がある。関連Sourceの静的照合に基づく更新であり、今回の文書更新では追加Build / GPU実行・Failure Injection・Commit / Mergeを行っていない。全Build ModeのClean Build / Link、全Scene回帰、Range / Reference Countの詳細検証、終了時解放および最終Commit結果は未確認。

---

## Decision: Textured Meshの完成を優先し、公開InterfaceからResource Management Architectureを再設計する

> **Follow-up (2026-12-22):** 2026-12-22のWork PlanではTextured Mesh内部の実装順を基本描画 → Mapping → 正式Resource管理に変更した。TODO-003完了後にTODO-084を進める大方針は維持する。

**Status:** Accepted / 作業順序・設計アプローチ確定 / 新Architecture未設計・未実装
**Date:** 2026-12-21
**Scope:** TODO-003 / TODO-084 / TODO-004 / 005 / 076 / 088 / 089 / B-08.E・F

### Context

Line / Untextured / Static・Dynamic Point / UI MeshのResource管理移行と基本描画が成立した。UI Textの局所移行を検討した際、Static側Registryの有無、Resource Managerの存廃・所有範囲、共通EBO、Static / Dynamicの管理単位が相互に関連し、既存全Vertical Sliceへの再変更案が生じた。

#### 問題となったこと

- Renderer Frontendが多くのResource Manager、Registry、GPU Buffer Manager、Render Resourceを直接所有し、加えて旧構造のResource群も保持する。各Meshの生成・終了・途中失敗時のRollback、Shader / VAO構築、Config、Diagnostics / Validation等を調整するため、Frontendの責務と変更範囲が拡大した。StatelessなMesh Resource Operations / Mesh Renderersへの処理分割後も、Ownerの集約に伴う負担は残った。
- Static / Dynamicの管理経路が非対称である。Static Point GeometryではManagerがRegistryとVBO Managerを所有する一方、Dynamic PointはFrontendがLinear VBO Managerを直接所有する。UI TextではStatic / Dynamicとも旧経路を維持している。長寿命の名前付きResourceとFrame単位で再利用されるAllocationの違い自体は正当であり、Registryの一律新設が必要という意味ではない。
- Geometry / Material / Texture / Font間でもResource Managerの有無、RegistryのOwner、生成・取得・解放の経路が異なる。UI Geometry ManagerはRegistry・VBO Manager・EBO Managerを所有するが、Phong Material / TextureはRegistry直接所有で足りる。FontはUI Textの旧Pipeline等の経路が残る。個々の差には理由がある一方、上位APIから見た責務の分担と内部構造の全体的整合性は再検討を要する。
- Shared Resourceの導入により、ResourceのLifetime / Ownershipを描画種別ごとに閉じる純粋なVertical Sliceが成立しにくくなった。Phong Material / Textureは複数Meshからの利用を想定する。UI Textの共通EBOはStatic / Dynamicの双方が同じIndex Patternを再利用する。Shared / Dedicatedの差を無視し、構造を揃えるためだけにEBO等を重複確保すれば、Memoryの無駄になる。
- 上位の各Mesh APIを横断して整理しないまま内部構造を個別に揃えようとすると、あるResourceのOwnerを変更するために他MeshのOwner、Lifecycle、Config、Validation、Diagnostics、生成・解放経路まで再変更する可能性がある。問題は構造体の大きさだけでなく、新機能追加・変更の影響を局所化しにくいことである。現時点で既存経路の不具合やMemory Leakが実証されたという意味ではない。

#### なぜこの問題に至ったのか

1. 当初のVertical Sliceは、未知の描画方式を一つずつ成立させ、Geometry・Material・Shader・GPU Storageの関係を明確にするための有効な構成だった。Resourceの共有が少ない段階ではSlice単位の独立Ownershipにも合理性があった。
2. 2026-10-15 / 10-25のFrontend直接Ownershipと中間集約層廃止、および2026-12-09のOwnership移管では、用途ごとに束ねられたRender ResourceからRegistry / GPU Buffer Managerを分離し、Resourceの独立管理や共用を可能にしようとした。共有要求が具体化するにつれ、Resourceの所有境界と描画処理の境界は必ずしも一致しなくなった。
3. 2026-12-13には、Geometry Registryと対応するBacking Buffer Managerを別々に選択できる構造の問題を抑えるため、両者を組として固定するOpaque Stateful Geometry Resource Managerを導入した。これは対応関係、AllocationとReleaseの責務・Lifetimeを隠蔽するためであり、全Resourceに同じManagerを付けること自体が目的ではなかった。
4. 2026-12-16のStateless Mesh Resource Operations / Mesh Renderers分割は処理の責務を分けたが、所有StateはFrontend Domain側に残った。2026-12-18のRender Resource廃止Target（Shader / VAOの直接Ownership等）は全面実装を先送りし、2026-12-19 / 21にはDynamic PointやMaterial / Textureに独立した管理責務のないManager / Pipelineを設けない判断を進めた。このため種類・Lifetimeごとに合理的な管理単位が異なり、Frontendに多様なOwnerが集まる現在の構成となった。
5. UI Textの局所移行がその限界を顕在化させた。Static側Registry新設、Dynamic側をPointに倣って別管理する案、静的・動的で共通のEBOをManager内外のどちらに置くかという案は、Resource ManagerがRegistryと対応Buffer Managerを所有するという従来の整理と衝突し得る。共通EBOを別々に持たせることで整合性を作るのは合理的でない。一方、Managerにすべてを集約すると過去に廃止・再評価したMesh単位のOwnership集約に近づく。

以上は過去の判断の単純な誤りではなく、対象MeshとResource共有要求の拡大、および局所的に妥当な責務分離の積み重ねによる構造上の問題である。全Meshを通して利用者に何の操作と契約を提供すべきかが未整理の段階で、内部Ownershipの統一を先に試みたことも、今回の設計議論が循環した理由の一つである。

2026-12-09の直接Ownership移管、2026-12-13のOpaque Stateful Resource Manager導入（Registryと対応Backing Buffer Managerの組の固定）、2026-12-16のStateless Operation Module分割、2026-12-18のRender Resource廃止Targetおよび2026-12-19 / 21の不要Facadeを設けない判断を再確認した。Resource Manager全面廃止、Static / Dynamic双方を所有するManagerへの拡張、Mesh別Ownership構造体の再導入はいずれも候補であり、今回は採用しない。詳細な比較は design_notes.md §22を参照する。

### Decision

1. UI Text Meshの新構造への移行を全面的に先送りする。既存Static / Dynamic Text描画・直接Draw / Reset、Font Right、共通EBOの現行契約を維持し、既存描画回帰の対象とする。Static UI Text Registry新設、Generator分離、Font Pipeline廃止、Text固有Manager等は未決定の候補とする。
2. TODO-003を先に完了する。B-08.A〜Dの成立済み構造をBaselineとしてB-03〜B-07（Builtin Texture）から再開し、既存Geometry / Registry / Resource Manager、Shader / VAO、Mesh Resource Operations / Mesh Renderers、Config / 描画接続方式を踏襲してTextured Meshを実装する。具体機能の成立に必要な局所変更・検証は行うが、全体Architecture変更やUI Text移行を先行Gateにしない。Diffuse / Specular / Normal Mapping、各Map省略、Default / 通常Resource、Lifecycle、既存描画回帰のDone Gateは維持する。
3. TODO-003完了後、既存TODO / Workplan / Refactoring Workplanと全Meshの実装・利用要求を横断的に把握する。TODO-084を統括Workとし、Mesh Resource Operations / Mesh Renderersの公開Interfaceを先に検討・合意する。Renderer Frontendの境界、Frame / Packet、取得・利用権・解放、描画・設定・Query、API入力 / Output、Result、Ownership / Lifetime、Validation責務まで整合する。本質的な差異を表す型・操作は許容し、見た目だけの統一を強制しない。Application向け公開APIとFrontend Domain内の描画Interfaceを区別する。
4. Interfaceの合意後、Resource Management Layerの導入を含むRenderer / Resource Architectureを一体的に再設計する。Resource Ownershipと操作のVertical Sliceを区別し、Shared Resourceに対応できる水平管理層を検討する。汎用Resource管理、Identity / Handle / Reference Right、Registry / Managerの存廃・共有、CPU / GPU Resource・Backing Storage・Asset / Loader・Lifecycle・Config・Diagnostics / Validation等の責務、Resource Domainの独立性を比較する。具体型・Owner・Dependency・Registry統合・Allocator・Directory・実装方式は未確定。TODO-004 / 005 / 084 / 076および関連残Scopeを横断的に扱い、重複実施を避ける。
5. 全体の設計を合意後、UI Text Meshを含む対象Sliceを整合した計画でRefactoringする。設計は横断的に行うが、実装・Review・Build / Regressionは依存順に分割する。保留項目は完了扱いにせず、担当TODOと検証条件を引き継ぐ。

### Rationale / Supersession

既存描画は成立しており、Textured MeshによるMaterial / Texture共有等の具体要求が揃ってから、実現したい公開Interfaceを起点に比較する方が合理的である。Shared Resourceにより所有単位は必ずしも描画種別に閉じなくなったが、処理のVertical Sliceは直ちに廃止しない。Resource管理の共有とGPU Bufferの物理的統合は別の設計判断とする。

今回の解決方針は、Resource Managerの数や内部構造を先に揃えることではなく、設計の順序を変えることである。

- **機能要求を揃える。** UI Textを既存構造のまま維持し、Builtin TextureとTextured Meshを現行Architectureで完了させる。複数のMap、Map省略時のBuiltin Resource、Material / Textureの共有・取得・解放などを実際の実装要求として確認する。未完成のMeshを残したまま汎用化することによる再設計の反復を避ける。
- **外部公開Interfaceから責務を定義する。** Renderer Frontend / Mesh Resource Operations / Mesh Renderersの利用側が必要とする操作と契約を全Meshで整理する。共通の取得・解放・描画・Query等は意味と契約の整合性を求め、Static / Dynamicの寿命、Text固有の生成契約等の差は残す。全関数を同一Signatureにすることは目的としない。
- **Interfaceを実現するArchitectureを設計する。** 合意したInterfaceをもとに、ResourceのIdentity、Reference Right、Ownership、StorageとLifetime管理をどこで担うべきか判断する。Shared Resourceに対応できる独立したResource Management LayerをFrontendの一段下に設ける方式も検討し、Frontendに集中した管理責務を移せるか、既存の型固有Semantic Ownerを損なわないか比較する。処理のVertical SliceはResource管理のHorizontal Layerを利用できるものとして検討する。過去に廃止した単なる中継・所有物の束ね直しを目的としない。
- **既存計画を俯瞰して一体的に変更する。** TODO・各Workplanの重複・依存関係を整理し、UI Textを含む全体の設計を先に合意する。その後、実装と回帰検証は依存順に行う。個別のMeshを合わせるたびに基本Architectureを変更する進め方を避ける。

評価時には、上位APIの意味の整合性、Frontendの実質的な責務・Mesh追加時の変更範囲、RegistryとBacking Storageの対応、Shared Resourceの重複確保回避、Resource Rightの取得・解放とRollback、Static / Dynamic固有Lifetime、既存描画・Diagnostics / Validationの維持を比較する。Managerの数、Frontendの行数、共通化率のみを成功条件としない。Resource Management Layerの導入可否および具体構成は後続設計で決定する。

2026-12-21時点のB-08.E / FにおけるUI Text先行移行・横断整理の着手順を置き換える。既存実装、過去Decisionの履歴、未検証項目を維持し、2026-12-18の未実装Targetも含め後続のInterface / Architecture設計で再評価する。Resource Management Layerの具体構成を確定したDecisionではない。

### Verification / Remaining Scope

最新照合Sourceは glce_source_context(20261221-062251).txt。今回は文書・設計議論のみで、Source変更、追加Build / GPU実行、Failure Injection、Commit / Mergeは行っていない。実施順の正本は glce_todo.md、TODO-003の局所実装・検証は glce_textured_mesh_workplan.md、Text固有残Scopeは glce_text_rendering_refactoring_workplan.md、未確定候補は design_notes.md に記録する。

---

## Decision: Builtin TextureをTexture Registryの構築時に生成・固定ID登録し、Registry Lifetimeで管理する

**Status:** Accepted / Implemented / 基本描画確認済み・詳細検証継続
**Date:** 2026-12-22
**Scope:** TODO-003 B-03〜B-06 / Builtin Texture Asset / Texture Registry / Renderer Frontend

### Decision

- Builtin TextureのPixel Dataは `resources/textures/builtin` の読み取り専用Static const `uint8_t` 配列として定義する。Getterはconst Pointerを返す。Asset ModuleはGPU ResourceやRegistryを所有しない。
- 1×1 RGB8、NEAREST / CLAMP_TO_EDGEでGPU Textureを生成する。以下のID・予約Resource Nameを共通定義に従って用いる。

| ID | Asset | Resource Name | RGB |
|---:|---|---|---|
| 0 | Red | `builtin.red` | 255,0,0 |
| 1 | Green | `builtin.green` | 0,255,0 |
| 2 | Blue | `builtin.blue` | 0,0,255 |
| 3 | White | `builtin.white` | 255,255,255 |
| 4 | Flat Normal | `builtin.flat_normal` | 128,128,255 |

- FrontendがTexture Registryを直接所有する。Registry Create APIはBackend Contextをborrowし、内部helper `builtin_textures_initialize()` で5 GPU ResourceとNameを生成し、全成功後に固定SlotへCommitする。Frontendは別途登録helperを設けない。正常に公開されたRegistry自身が全Builtinの存在を保証する。
- Configは通常Texture登録数を指定し、内部容量へ `MAX_BUILTIN_TEXTURE_COUNT` を加算する。ID / Capacity上限と配列サイズを検査する。Builtinと通常登録Resourceは同じEntry型を使い、ID範囲によって区別する。
- Builtin EntryのReference Countは常に1とし、Acquire / Releaseで増減させない。通常Releaseから破棄を除外し、Registry Deinitialize時に所有するGPU ResourceとNameを破棄する。通常Resourceの登録・共有・最終Releaseの契約は維持する。
- Registry Validatorは完成済みRegistryのBuiltin登録・Reference Countを検査し、DeepではEntry、固定Name、通常Entryの予約Name衝突を検査する。未構築の一時内部状態を完成済みRegistryと同一視しない。
- 回復可能な構築失敗では未Commit Resource・Nameをhelperが解放し、Registry CreateがAllocatorをRollbackする。登録後はRegistryがOwner。DATA_CORRUPTED確定後は通常Cleanupを行わない。Static Pixel Data自体はAllocatorに移譲・解放しない。
- BuiltinはAssetの分類、Defaultは未指定Mapへの利用目的である。White IDをDiffuse / Specular（Unit 0 / 2）で共用し、Flat NormalをNormal（Unit 1）に使用する方針を維持する。RGB8の量子化誤差は検証時に考慮する。

### Rationale / Supersession

Builtinの存在保証・固定Slot・LifetimeのSemantic OwnerはTexture Registryである。Registry構築時にこのInvariantを完成させれば、Frontend側に追加の登録手順・部分構築状態を公開する必要がない。通常Textureと同じResource表現・Entryを使用しつつ、固定1のReference CountとID範囲判定により通常の利用権管理から分離する。Default用途ごとのGPU複製やBuiltin専用Registryを新設しない。

2026-12-11「Builtin Textureを静的Assetとし、Renderer Frontend初期化時に登録する」のうちFrontend側独立生成・登録やRegistry CreateのBackend非依存という案を本Decisionで置き換える。静的Asset・Registry Ownership・通常Reference Countとの分離は維持する。実施・残検証の正本は `glce_textured_mesh_workplan.md` §3A。

---

## Decision: Builtin Textureと任意色のSolid Color Texture取得経路を併存させる

**Status:** Accepted / 実装・基本描画確認済み
**Date:** 2026-12-22
**Scope:** Texture Import Config / Mesh Resource Operation / test_scene / B-06〜B-07

### Decision / Rationale

Builtinは不変で頻繁に使う既知Asset、Solid Color Textureは任意RGBの色を指定する通常Resourceとして用途が異なる。Builtin導入のみを理由に既存Solid Color生成・Import Config・Resource Operationの分岐を削除しない。Solid Colorの一時Pixel Dataの生成・Upload・解放と通常ResourceのName / Reference Count / Lifetime契約を維持する。共有のためだけの新Pipeline / Facadeは導入しない。

test_sceneでは既存Amber / TurquoiseのSolid ColorとBMP描画を残し、Builtin Red / Flat NormalのUI Meshを2つ追加した。開発者が描画正常を確認した。

旧B-06 / B-07のSolid Color置換・廃止計画、2026-12-11のBuiltin Decision、2026-12-21のTexture Resource Manager / private helper DecisionのSolid Color廃止部分をこの判断で更新する。既存廃止済み旧Texture Pipeline・旧Frontend専用APIを復活させる判断ではない。

---

## Decision: Textured MeshはGeometry・Phong Material・3 Texture IDを直接保持し、既存Registryを共有する

**Status:** Accepted / Design confirmed（正式統合は未実装）
**Date:** 2026-12-22
**Scope:** TODO-003 / Textured Mesh / Phong Material / Texture Registry / Resource Lifetime

### Decision

```c
typedef struct textured_mesh {
    uint16_t geometry_id;
    uint16_t phong_material_id;
    uint16_t diffuse_texture_id;
    uint16_t specular_texture_id;
    uint16_t normal_texture_id;
} textured_mesh_t;
```

Phongの基本反射特性は既存 `phong_material_t` を変更せず利用する。TextureとPhong MaterialのIdentityとLifetimeは現行Frontend直接所有の各Registryへ委譲し、Untextured Mesh / UI Mesh等と共有可能とする。GeometryはTextured Geometryの独立管理を予定する。Mesh Value自身はTexture実体・Geometry実体を物理所有せず、Resource Operationが構成Resourceごとの取得Rightを管理する。全取得後のOutput Commit、回復可能な途中失敗のRollback、通常ResourceのReleaseとBuiltinの固定Lifetimeを維持する。

旧 `textured_material_t` / `texture_map_t` はSourceに残るが採用せず、未使用を確認した上で廃止対象とする。Textured Material専用Registryを追加しない。Map未指定はBuiltin Defaultへ解決し、指定ResourceのImport失敗と区別する。Diffuse / Normal / Specular Unitは0 / 1 / 2。

### Rationale / Revisit

既存のShared Resourceの仕組みを直接流用し、Texture Map個々のIdentity / LifetimeとPhong値を独立に扱える。反射特性とTextureの組合せ自体を一つのMaterial Identityとして共有する旧案にも利点があるが、現段階では専用Registryと依存Lifetimeを追加しない。必要性が具体化した場合、TODO-084の公開Interface起点のResource Management Architecture再設計で比較する。

2026-10-09のUntextured / Textured Material構成Decisionと2026-11-24のPhong命名Decisionを踏まえ、既存Work Plan / Notesの5 ID案を再確認・確定した。旧Decisionの反射特性とTextureの区別は維持し、専用Textured Material Value / Registry案を今回の実装対象から外す。

### Implementation / Verification

2026-12-22のWork Plan改訂で、①既存PhongベースのIndexed Cubeの暫定描画、②Diffuse / Specular / Normalの段階的な新規実装、③現行Resource管理への正式統合の順に変更した。これは開発・検証手段であり、暫定経路を最終公開Interfaceに採用する判断ではない。最終の5 ID構成・既存Registry共用・全Map省略・Lifecycle・回帰Done Gateは維持。UI TextとResource Management Layerの全面再設計はTODO-084へ保留する。

照合Source: `glce_source_context(20261222-040124).txt`。Builtin実装・基本描画成功はSourceと開発者報告、Textured Vertex型 / Validator追加は静的確認、5 ID契約は設計合意。Textured Geometry / Shader・Mapping・正式Resource管理は未実装。追加Build / GPU実行・Failure Injection・Commit / Mergeは未実施。


---

## Decision: Textured Meshの基本Vertical Sliceを先行実装する

**Status:** Accepted / 基本Engine実装済み（実描画・Mapping未完了）
**Date:** 2026-12-23
**Scope:** TODO-003 / TODO-084 / Textured Mesh / Implementation Sequence

### Decision

2026-12-22の暫定test_scene描画 → Mapping → Registry等正式統合という実装順のみを置き換える。既存Untextured / UI等を基準実装としてGeometry、Registry、Resource Manager、Import Config、Frontend Lifecycle / Shader、Mesh型、Mesh Resource Operation / Mesh Renderer、Render Packetを順次成立させる。Build可能な状態を維持するためFrontend・Shader・Mesh型を必要な依存より先行して実装することを許容する。test_scene専用の暫定Frontend APIは設けず既存の正規Interfaceで基本描画を確認する。5 ID構成、Phong、共有Registry、Map省略・Load失敗の区別、最終Done Gateは変更しない。

Textured Geometryは完成済みVertex / U32 Local IndexをborrowしてUploadし、VBO / EBO RangeとOptional Local AABBを保持する。CPU Vertex / Index Arrayを永続所有しない。RegistryがName・Reference Count・Geometryを、ManagerがRegistryと独立VBO / EBO Managerを所有する。CapacityはGeometry数、Vertex数、Index数、最大Allocation数を独立指定し、Byte Sizeは要素サイズからChecked Arithmeticで算出する。FrontendがManager・対応Render Resourceを所有し、VAOにEBOを関連付ける。Import ConfigはNameをコピー所有、入力配列をborrowする。現行はVertex入力のみ、FILE追加に合わせてValidatorを拡張する。

基本描画段階ではGeometry / Phong MaterialのReference Rightだけを取得 / Releaseし、3 Texture IDはPlaceholderである。この段階のゼロ値をBuiltinへの利用権として扱わない。Textureの取得・省略解決・Binding・Rollbackは各Map導入時に既存Texture Registryを共用して実装する。Mesh専用RegistryやTexture / Material専用Managerは新設しない。

### Rationale / Revisit

既存Vertical Sliceの実装パターンが確立しているため、新たな暫定経路を経由するより正規経路を直接成立させる方が、後から置換するコードを減らし、局所Review・依存順の実装を続けやすい。Mappingの演算学習と描画確認は引き続き段階的に行う。TODO-084の全体Architecture再設計を先行させない。

Render PacketはMesh種別ごとに同一パターンのAPIが重複しているため、TODO-084の後続設計へ登録する。共通APIだけを追加する案に加え、データ構造自体を工夫する方向を優先して検討する。具体的なStorage形式・型安全性・Lifetimeや共通化範囲は未確定であり、今回の基本描画完成を待たせない。

### Implementation / Verification

最新照合Sourceは `glce_source_context(20261223-001136).txt`。対象9 CファイルのDEBUG / TEST / RELEASE構文確認（警告なし）、実際のCPU Allocator / Registry / Manager / Resource Operation / Render Packet / Mesh RendererとGPU Backend・Shader呼出しのMockを組み合わせた局所Testを3 Modeで実施。名前による取得・共有 / Release、Material取得失敗時のRollback、不在IDのRelease Preflight、Local AABB、Packet容量 / Reset / Read、非ゼロVBO / EBO RangeからのU32 Indexed Drawの引数、対象経路のCPU Allocation残留なしを確認した。Shaderは別途Mesa llvmpipeのOpenGL 4.5 Core上でGLSL 330のCompile / Linkおよび12 Uniform Locationを確認した。これらは全体のClean Build / Linkや開発者環境での実描画結果ではない。Sample RobotのPacket初期化ではUntextured Mesh容量がTextured Mesh位置に渡される不整合を確認（修正した引数で局所Test成功、最終Sourceへの反映は未確認）。 基本Vertical SliceのEngine側実装は完了したが、test_sceneのCube組み込み・Camera / Light更新・単色実描画、3種MappingとTexture Right、全Scene回帰・最終Commit / Mergeは未確認または未実装。詳細な進捗・検証は `glce_textured_mesh_workplan.md`、後続設計は `glce_todo.md` / `design_notes.md` を参照する。

---

## Decision: GLCE Native Assetを導入し、外部Formatの変換をOffline Toolへ分離する

**Status:** Accepted / Implementation Pending
**Date:** 2026-12-25
**Scope:** TODO-084 / TODO-086 / Asset / Loader / Application Interface

### Decision

- RuntimeがOBJ / MTL / STL等の外部Formatを直接受理する構造を主経路とせず、Python Asset ConverterがGLCE Native Assetへ事前変換し、GLCE LoaderがNative Assetを読み込む構造を採用する。既存STL LoaderはNative Assetへの移行後も当面保持する。現行の主経路へ復帰させることは前提とせず、実装を残した上で今後の必要性に応じて存廃を再評価する。
- Geometry File FormatはMesh種別に対応した専用形式とし、今回新規定義するのはTextured GeometryとUntextured Geometry。現行Vertex LayoutとIndexed / Non-indexedの差を維持する。Binaryのみを採用し、version、Little Endian、IEEE 754 binary32等の詳細は別途Asset File Format仕様書を正本とする。UIの既存 `.ui_geom` は維持し、新規Binary Formatの追加を先行しない。ASCII Geometry Loaderは保留し、必要性が生じた時点でLoader内の実装事項として再検討する。
- Phong Materialは既存のASCII Key-Value形式 `.phong_mat` と現行の反射特性・省略時規約を維持し、必須versionを追加する。新VersionのLoader対応および従来Material Fileへのversion追記は今後の実装事項。Texture Assetは既存BMPを用いる。
- Mesh AssetはGeometry / Phong Material / Textureを参照するASCII Key-Value形式とし、RuntimeのRegistry IDを永続化しない。Textured / Untextured Meshの個別Formatを採用する。Asset RootはApplicationが生成してAPIへ渡す。Resource NameとAsset Root基準のSubdirectoryを分離し、既存のResource NameによるRegistry Identity契約を維持する。同一Registry内で異なるResourceへ同名を割り当てない。Composite Keyの再検討（TODO-063）は後続とする。
- Texture ResourceそのものはPhong Materialへ従属させず、Mesh Assetが用途別のTexture参照を保持する。Phong MaterialはTextured / Untextured Meshで共用し、Texture RegistryはUI等からも共用可能とする。
- Textured MeshのMap指定は任意とし、Engine側で個別に省略を解決する。Diffuse / SpecularはBuiltin White、NormalはBuiltin Flat Normalを用いる。明示指定されたAssetの読み込み失敗を省略扱いにしない。選択はMesh組立て側の責務とし、Python ToolにEngineのBuiltin IDを永続化させない。

### Rationale

Runtimeが外部Asset Formatごとの複雑な解析と変換を負わず、現在のGLCEが必要とする描画Dataを直接受理できるようにする。GeometryとMaterialの用途・Data量の違いを尊重し、全Assetに共通Container / ASCII / Binaryを強制しない。Tangent / Handedness生成・量子化・外部Format変換をOffline側で実施し、RuntimeのLoaderは受理するFormatと必要なBoundaryの検証を担当する。Python Toolの詳細仕様と検証方法は着手時に決める。

---

## Decision: ApplicationにMesh単位のImport / Releaseを公開し、Resourceの取得・組立てをEngine内部へ閉じる

**Status:** Accepted / Implementation Pending
**Date:** 2026-12-25
**Scope:** TODO-084 / Renderer Frontend / Mesh Resource Operations

### Decision

- Native Asset Fileから取得するStaticな名前付きMeshのApplication向け取得操作は `xxx_mesh_import` とし、Frontendの公開APIでは既存の命名体系に従う（例: `renderer_frontend_textured_mesh_import`）。既存Resourceを暗黙にAcquireする意味は契約として保持するが、Applicationは個別Geometry / Material / Textureの登録有無や取得手段を意識しない。Mesh単位のReleaseで取得した利用権を返却する。
- Mesh LoaderはMesh Fileを解析し、Mesh Descriptor / Configとして参照情報を返す。Loader自体は参照先のGPU Resourceの生成・Register / Acquire / Releaseを行わない。Mesh Resource OperationがDescriptorに従って各Resourceを取得し、Mesh Valueを組み立てる。
- Resourceの登録済み判定は既存Registryの契約を利用する。既存ResourceならAcquire、未登録ならLoad / Create / Registerし、一時Dataは利用完了後に解放する。回復可能な途中失敗では今回取得した利用権のみをRollbackし、DATA_CORRUPTED確定後は既存のfail-stop方針に従う。Mesh Valueは全取得が成功した後に公開する。
- Mesh専用Registryを追加せず、Textured Meshの5 ID構成と独立したGeometry / Phong Material / TextureのIdentity / Reference Rightを維持する。Mesh Valueの単なるコピーによって利用権を増やさない。このMesh単位の公開Import契約はNative Asset Fileからの取得を対象とする。Runtime生成・Dynamic等の固有取得方法は2026-12-29のRuntime生成に関するDecisionに従い再評価する。

### Rationale / Supersession

2026-12-21の公開取得APIを `import_or_acquire` とする命名判断を、意味的契約を維持したまま置き換える。利用側が必要とするのはMeshの利用開始であり、Resource登録状態による内部処理の分岐ではない。外部公開Interfaceを先に決め、内部構成をそれに合わせる2026-12-21の設計順序を継続する。

---

## Decision: Geometry Resource Managerを廃止し、Resource DomainとMesh Resource Operationsの内部処理を分離する

**Status:** Accepted / Implementation Pending
**Date:** 2026-12-25
**Scope:** TODO-004 / TODO-005 / TODO-084 / TODO-089 / Resource Ownership

### Decision

- 現行Stateful Geometry Resource Managerを廃止する方向を採用し、RegistryおよびGPU Buffer ManagerのRuntime OwnerをRenderer Frontendに戻す。既存のPhong Material / Texture RegistryのFrontend直接Ownershipも維持する。Frontendを経由してResourceをMesh種別から独立して共用できる構成を目指すが、異なるGeometry型を単一Registryへ統合することやGPU Bufferの物理的共用を一律には要求しない。
- 対応するRegistryとVBO / EBO Managerの組の固定・Lifetime整合はFrontendが担う。Geometry Registryの終了・Range解放はBacking Buffer Managerの終了前に実施する。Managerを単に削除して組の保証を失わせない。既存GeometryのRange Ownership、RegistryのResource Name / Reference Right、Temp CPU DataとGPU ResourceのLifetime分離は維持する。
- 各Resource Domainの基本配置をResource本体・Loader・Registryとする。Geometry種別ごとに `geometries/xxx_geometry/` を設け、`geometry.h/.c` と `loader/`・`registry/` を同一Domain配下に配置する方向を採用する。Material / Textureも同様のDomain分離とし、Mesh LoaderはMesh側に配置する。存在しない責務（例: Frame単位のDynamic Resourceに不要なRegistry）を構造の対称性だけのために新設しない。Resource DomainのSystemsからの物理的独立化の残Scope（TODO-004）は必要なDependencyを確認して扱う。
- Resource DomainにPipelineを設けない。ResourceのLookup / Acquire / Load / Create / Register / 一時Data解放等の連携は上位のMesh Resource Operationsが担当する。局所処理はPrivate Helperとし、肥大化や合理的な共用要求が生じたときは同Domain内限定のInternal Moduleへ分離する（例: `renderer_frontend/mesh_resource_operations/internal/`）。Internal Moduleは非公開Header / Sourceを持つStatelessな実装分割で、独立した永続State、RegistryまたはBufferのOwnershipを持たない。
- 独立した汎用Resource Management Layerは今回新設しない。型固有のResource Module、Registry、FrontendのOwner責務、Mesh Resource Operationの組立て責務を利用する。適度な重複を許容し、Layer新設・共通化そのものを目的としない。既存Font / UI Textの固有Pipelineや未移行箇所は別途移行範囲を確認して扱い、不要なPipelineを新設しない。

### Rationale / Supersession

2026-12-13のStateful Geometry Resource ManagerはRegistryとBacking Buffer Managerの対応関係を固定するため採用した。この動機は維持するが、今回のMesh単位公開APIとFrontend直接Ownershipでその関係を保証し、Statefulな中間Ownerを減らす。Resource DomainをResource単位で整理し、Mesh処理のVertical SliceからResource共有を分離する。下位に一部だけPipelineが存在する非対称な構成を避けつつ、上位の実装規模に合わせた内部コード分割を許容する。2026-12-21時点で未確定だったResource Management Layerの比較について、今回の採用範囲では新設しないと決める。UI Text / Font固有仕様、Packet / Frame Lifecycle、Buffer実共有、Configの細部は必要な後続設計を残す。

---

## Decision: ModelはMeshと座標階層を組み合わせる上位Domainとし、Rendererへ逆依存させない

**Status:** Accepted / Deferred Implementation
**Date:** 2026-12-25
**Scope:** TODO-015 / TODO-052 / Model Framework

### Decision

- Model Asset（既存 `.glce_model`）はMesh Assetへの参照、Mesh Bindingの名前とCoordinate ID、Local TransformとParent関係を保持する。個別Geometry / Material / TextureのFile FormatをModel Loaderへ持ち込まない。
- 汎用Model Framework / Model Loaderは将来的にApplicationからEngine内の独立したModel Domainへ移設する。Model FrameworkはRendererの公開Mesh Import / Release APIを利用し、RendererはModel Frameworkに依存しない。Model Registryは新設しない。
- 現行Model Resource Mapが保持する共有Mesh Bindingと初期Transform Tree、Model個体が保持する独立したTransform Treeという分離を維持する。Model Resource MapはMesh利用権のRelease責務を担い、個体より後に破棄する。Robot固有の姿勢制御、入力、表示方針等はApplicationに残す。
- Model Frameworkの新Mesh APIへの追従は、局所的な旧Framework修正ではなく後続のFramework再設計と併せて行う。Model Framework移設・本格Model Loaderの仕様 / 実装、Debug Meshの責務やModel Assembly等の具体設計はUntextured Modelを基準に進め、その後Textured Modelへ展開する。

### Rationale

Geometry / Material / Textureの組立てをMeshに閉じ、ModelはMeshとCoordinateを組み合わせる責務に限定することで、Model LoaderとRendererの内部Resource表現を分離する。Common Motor等の同一Mesh Assetを別Coordinateに関連付け、構成Resourceを共有しながら独立したModel Instanceの姿勢を維持できる。

---

## 2026-12-25 Decision群の実装・検証状態

上記は設計合意であって実装完了ではない。予定する最初のBranchは `refactor/mesh-asset-pipeline`。Asset仕様書・専用Workplanは別途作成し、Python Toolの具体仕様を検討してから実装する。小規模OBJのNative Asset変換、Native Loader / 新Mesh API経由の描画、既存Asset・Sceneの追従と回帰を今回の区切りとする。Model Framework移設 / Model Loader、Sponzaの本格対応は後続。着手順・残Scopeは `glce_todo.md` を正本とする。今回の設計・文書更新では `glce_source_context(20261224-003837).txt` の関連Moduleを静的照合したのみで、Source変更、Build / GPU実行、Failure Injection、Git Branch作成・Commit / Merge結果確認は行っていない。

---

## Decision: Resource Ownership再設計前に主要な上位利用形態とInterfaceを確立する

**Status:** Accepted / Implementation Pending (Phase 3 onwards)
**Date:** 2026-12-28
**Scope:** TODO-084 / 005 / 015 / 052 / 076〜078 / 089

### Decision

- Native Assetの単一Mesh経路を成立させた後、Untextured Model Frameworkを先行して再設計し、Sample RobotのNative Asset対応と描画復旧を進める。その構造をTextured Modelへ展開し、Model LoaderとUI / Text Rendering Architectureを具体的な利用例で成立させる。その後にResource Ownershipの全面再設計を行い、残存ModuleのDirectory Layout / Result Code Domainを整理する。
- 上位の利用要求・公開Interface・利用権 / Lifetime・共有要求を先に明確にする。必要な局所的Owner変更は先行実装中に許容する。2026-12-25のGeometry Resource Manager廃止・Frontend直接Ownership・独立汎用Resource Management Layerなしの採用方向を撤回しない。詳細は上位要求に基づき評価する。
- 通常Texture AtlasはUIの利用要求から設計する。既存Font AtlasのPacked Glyph Data / Texture Samplingと通常画像Atlasを無条件に共通化しない。Atlasの具体採否・方式や汎用GUI構造は今後決定する。

### Rationale / Supersession

単一Mesh経路だけではModel単位の複数Mesh共有と長寿命Resource、複数UI要素、Static / Dynamic Text、Font利用権、Texture領域共有・GPU StorageのLifetime等の全主要要求が揃っていない。実需要のない構造先行の変更を避け、2026-12-21の公開Interface起点の原則を維持する。2026-12-25 / 26の着手順のみ更新し、既存実装のOwner・Lifetimeを先行して変更したとは扱わない。

---

## Decision: 既存Demo Sceneの機能拡張をEngine Architectureの実利用対象とする

**Status:** Accepted / Implementation Pending
**Date:** 2026-12-28
**Scope:** TODO-015 / 052 / 076〜078 / 084 / 090〜092 / Scene

### Decision

- Sample RobotとSTL ViewerのNative Asset移行後、Sample RobotへオリジナルWorkcellを追加して複数Textured MeshのModelを利用する。姿勢・状態表示Operation Panelを追加し、STL ViewerのModel / Geometry情報・Diagnostics等のPanelでUI / Text Interfaceの再利用性を確認する。
- Workcellの設備Assetはオリジナルに生成し、必要なMesh / Material / Texture・生成手順を整備する。Alpha Testing / Blending、両面Lighting、Mipmap等は具体的な設備で段階的に検証する。具体資産・機能・寸法・Panel Layoutは着手時に決定する。
- test_sceneは引き続き局所機能検証に用い、代表Demo拡張の主題にはしない。従来のアイテム選択専用UI Text Sceneは要求例として履歴に残し、別Sceneの作成を必須としない。Broken Stone SlabはNative Textured Meshの基本描画・Mapping検証に用いる。
- Sponza / Bistroは本格Sceneの後続候補、Emerald Squareは大規模性能評価候補とする。大規模最適化は実需要から設計する。
- Asset Pipeline Refactoring専用Workplanは設けず、TODO-084に進行順と完了条件を集約する。設計背景はDesign Notes、Text固有のCheckpointは既存Text Workplanに保持する。PhaseごとのBranch分割は必要に応じ判断する。

### Rationale

利用するSceneの機能を積み上げる過程でEngineの実需要・Interface・Resource Lifetimeが明確になる。現存Demoの価値を高め、独立した機能試験だけでは確認しにくい再利用性を評価する。重複Documentationを避ける。

---

## Decision: 複数Textured Meshの組立ては上位Model Frameworkが担う

**Status:** Accepted / Implementation Pending
**Date:** 2026-12-28
**Scope:** TODO-015 / 052 / 084 / 086 / 092

### Decision

- Textured Meshは現行のGeometry / Phong Material / 3 Texture IDを持つ値型を維持し、複数MeshのModel構成を表すために複数Geometry / Materialの集合型へ変更しない。
- 2026-12-25のModel上位Domain・Renderer逆依存なし・Model Registryなしの方針に従い、まずUntextured ModelのFrameworkを再設計し、成立したResource Map / Coordinate / Transform Treeの構造をTextured Modelへ展開する。Model AssetはMesh参照とCoordinate Bindingを保持する。既存Modelとの具体的な共通化・Mixed Assembly・Loader仕様は今後決定する。
- 各Textured GeometryのLocal AABBを既存Debug Line Mesh経路で可視化する。Model側は対応Coordinate・利用権を管理し、RendererへModel固有の表示方針を逆流させない。
- OBJ Converterの複数Material分割とModel Assetの生成対応を具体化する。Material / Textureの共有と空間的まとまり・将来のCulling粒度の双方を考慮し、全GeometryをMaterial単位で一律結合するとは決めない。

### Rationale

Resource管理単位と複数Meshの組立て単位を分離し、Mesh単位公開Import / Releaseと既存Resource共有の意味を維持する。Sample Robot WorkcellでModelとGeometry / Textureの関係を実利用してから、下位Owner構造を再評価できる。

---

## 2026-12-28 Native Asset Decision群の実装・検証状態

2026-12-25に合意したOffline Native Asset変換、Textured Mesh単位Import、Asset Root基準参照、Map省略時のBuiltin解決という方針に基づき、単一Material OBJの変換とNative Asset経路の初回Scene描画が成立した。Geometry Header予約領域、Config Utility Token最大長拡大・Converterの31文字制限廃止と関連文書の整合を反映する。この時点では従来Import経路が併存し、Untextured移行・Model / UI拡張・Geometry Resource Manager廃止は未実施であった。その後の進捗・残Scopeは `glce_todo.md` を参照する。具体File FormatのByte LayoutはAsset仕様書、現行API ContractはSourceを正本とする。

2026-12-27のSource ContextおよびTextured Mesh Resource Operationの途中Snapshotのレビューと、開発者の最終修正・Broken Stone Slab描画成功・制限見直しの報告に基づく。最終Sourceとの差分、全Build Mode / 全Scene回帰、Map全8構成、Failure Injection、全Resourceの終了時解放、Commit / Merge結果は未確認。本更新では追加Source変更・Build / GPU実行を行っていない。

---

## Decision: MeshのLocal AABB可視化に必要なLine Mesh生成をRenderer Frontendへ移管する

**Status:** Accepted
**Date:** 2026-12-29
**Scope:** Renderer Frontend / Mesh Resource Operations / Geometry Registry / Debug Visualization

### Decision

- Textured MeshとUntextured Meshについて、元のMeshが参照するGeometryのLocal AABBから可視化用Line Meshを生成する公開APIを提供する（`renderer_frontend_textured_mesh_aabb_mesh_create()` / `renderer_frontend_untextured_mesh_aabb_mesh_create()`）。Callerは元のMesh、描画色、出力先を指定する。
- AABBの生成要否をImport時に指定し、GeometryがOptional Local AABBを保持する既存方針は維持する。可視化用Line Meshの生成時にCPU Vertex Dataを再ロードしたり、GeometryのAABBを再計算したりしない。
- 元のGeometryのResource NameはRegistryのResource Name取得契約を通じて取得し、派生Line Geometryの名前はEngine側で決定する。現行命名は元のResource NameにMesh種別を含む `_textured_debug_aabb` または `_untextured_debug_aabb` を付加する。
- AABBからLine Vertexへの変換は既存Geometry Conversionを利用し、通常のLine Geometryとして登録する。元のGeometryはLine Meshそのものを所有せず、生成されたLine Meshは独立したResourceの利用権を持つ。Callerが必要な期間保持し、通常のLine Mesh Releaseで返却する。
- Render Packetへの登録はCallerが行う。元のMeshをPushした際にDebug Line Meshを暗黙に追加しない。対応するModel Matrixを使用してLocal AABBを可視化する。Model Frameworkでの共有・Coordinate Binding・表示方針の具体設計は後続とする。
- 今回の公開APIは上記2種のMeshを対象とし、他のMeshへの機械的な横展開は要求しない。

### Rationale / Supersession

ApplicationにAABB取得、派生Resource Name生成、Line Vertex変換、Line Mesh Importの詳細を要求する必要はない。Engine内部の既存Geometry / Registry / Line Resource管理を利用して可視化用Meshを生成し、Applicationには表示・Transform・利用権の管理を残す。Render Packetの容量や内容を暗黙に変更しない。

2026-12-12および2026-12-14のAABB関連DecisionにおけるTextured / Untextured Mesh向けCaller側変換・Importを本Decisionで置き換える。Optional Local AABBの保持、AABB数値と可視化用Line Geometryの分離、通常Line Resourceの利用権およびLocal座標系の意味は維持する。同名派生Resourceの共有・色を含むIdentityの扱いはModel FrameworkやResource Ownershipの再設計時に実需要から評価する。

---

## Decision: Native Asset ImportとRuntime生成を区別し、Mesh単位の新規Runtime Import APIを見送る

**Status:** Accepted / Resource単位の公開APIは未確定
**Date:** 2026-12-29
**Scope:** TODO-084 / TODO-005 / Renderer Frontend / Runtime Resource Generation

### Decision

- Native Asset FileからのMesh単位Import / Releaseは維持する。Mesh Descriptorの参照先Resource取得・組立てをEngine側で担う契約は変更しない。
- Textured MeshとUntextured Meshに対する新規のMesh単位Runtime Import API（CPU Vertex / Index・Material・Texture等を同時指定するAPI）は現時点では新設しない。
- Runtime生成では、Geometry / Material / Texture等を必要に応じて個別に生成・取得し、Resource IDをMesh Valueへ設定して構成する方式を有力候補とする。ただし、Registryへの直接アクセスをApplicationへ公開するか、Renderer Frontend等を経由するか、生成・取得・解放の具体APIと利用権の責務は未確定とする。
- 具体的なResource単位のRuntime生成APIは、主要な上位利用要求を確認した後のResource Ownership再設計（TODO-084 Phase 5 / TODO-005）で判断する。Resource Manager廃止・Registry Ownershipの検討と切り離して先行確定しない。
- 既存のDebug Axis、Line / Point、UI、Dynamic等に必要なRuntime生成経路とEngine内部のResource生成機能は維持し、各利用経路の移行時に不要になった処理だけを削除する。

### Rationale / Supersession

Native Asset Importは、Fileに記述されたResource参照の解決とMeshの組立てをまとめて提供することに価値がある。一方、Runtime生成では構成Resourceをすべて同時に生成するとは限らず、既存Resourceの再利用、個別の生成・取得、異なる生成元の組合せが必要となり得る。Mesh単位で全ての組合せを受理するAPIは引数と契約を複雑にし、未確定のOwnership構造を先行固定する可能性がある。

2026-12-25のMesh単位公開Import / Release DecisionをNative Asset経路に限定して維持する。Mesh Vertical Sliceの基本Architectureを揃えることと、個々のMeshに同じ機能を提供することは区別する。Runtime生成機能そのものを廃止する判断ではない。

---

## Decision: Static GeometryのLocal AABB保持を必須化し、Debug AABB / Debug Axisを独立したRuntime生成Resourceとする

**Status:** Accepted / Implemented
**Date:** 2026-12-30
**Scope:** Geometry / Mesh Config / Renderer Frontend / Debug Visualization

### Decision

- Line Geometry、Static Point Geometry、Point Normal Geometry、Textured Geometryについて、Local AABBの生成・保持を必須とする。
- Local AABBはGeometry生成時に入力Vertex Dataから算出し、`aabb_3d_t`をGeometry内部に直接保持する。生成有無を指定するOptionおよびOptionalなPointerによる保持を廃止する。
- Dynamic Point Geometryについては、既存のOptional Local AABB生成契約を維持する。今回の必須化の対象には含めない。
- Mesh Configから`create_aabb`および`create_axis`を廃止する。Mesh ConfigはMeshを構成するResourceの参照情報を定義するものとし、Debug Meshの生成指定を保持しない。
- Debug AABB MeshはNative Asset Importから独立したRuntime生成Resourceとする。Callerからの明示的な要求に応じて、Renderer Frontendの既存の`xxx_mesh_aabb_mesh_create()`を使用する。保持済みLocal AABBから通常のLine Meshを生成・取得し、元のGeometryのVertex Dataを再取得しない。
- Debug Axis MeshもNative Asset Importから独立したRuntime生成Resourceとする。Callerからの明示的な要求に応じて、Untextured / Textured Mesh用の既存の`xxx_mesh_axis_mesh_create()`を使用する。元のGeometryのLocal AABBを利用して表示サイズを決定し、3軸のUntextured Meshを生成・取得する。
- Debug AABB / Debug Axisの生成要否・生成タイミング・利用権の保持と解放・Render Packetへの登録はCallerが決定する。Runtime生成は毎Frameの生成を意味せず、Scene初期化時など必要なタイミングで取得して保持し、表示・非表示は描画要求によって切り替えられる。元のGeometryやMeshにDebug Meshを保持させない。
- 今回の対応では、Debug Mesh専用のRegistry、Manager、Shader、Draw API、または本体MeshとDebug Meshを一体化したImport結果の構造体は新設しない。

### Context

従来はLocal AABBを必要とする利用側が生成要否を判断し、その指定をGeometry生成処理まで伝播する構造としていた。

しかし、Local AABBはDebug AABB描画だけでなく、Cameraの初期配置、Floor Gridの設定、Debug Axisのサイズ決定など、既に複数の用途で利用されている。

また、Mesh ConfigによるDebug Mesh生成指定を実際に反映するには、Mesh Import時のDebug Mesh生成処理に加え、生成されたMeshの保持先、OwnershipおよびLifetimeを新たに設計する必要があった。

そこでLocal AABBの保持と、Debug AABB / Debug Axisそれぞれの生成を独立した責務として整理した。

### Rationale

#### Local AABBの必須化

- Local AABBは既に複数の用途で使用されており、その生成要否を個別に指定する必要性が低下している。
- 生成Optionを廃止することで、Application側の設定およびGeometry生成に関するAPIを簡素化できる。
- 必須保持とすることで、OptionalなMemory Allocation、NULL状態の管理、AABB未生成時の取得失敗、登録済みResourceの生成条件との整合性管理が不要となる。
- Local AABBをGeometry固有の幾何情報として扱うことで、全体のResource構造および利用契約を単純化できる。

#### Debug AABBのRuntime生成

Local AABBはGeometry固有の幾何情報であるが、Debug AABBはその情報を観察するための描画Resourceである。

Debug AABBが必要かどうかはAsset固有の性質ではなく、Applicationの利用目的に依存する。そのため、Local AABBを必須保持とすることは、可視化用Line Meshの生成を必須とすることを意味しない。

Debug AABBの生成をMesh Importへ組み込むのではなく、必要に応じてCallerが既存のRenderer Frontend APIを明示的に呼び出してRuntime生成する方式を維持する。既存のLine Meshの描画経路とResource Ownershipを利用でき、Mesh Importの責務を拡張する必要がない。

#### Debug AxisのConfig指定廃止とRuntime生成

Debug AxisはGeometryやMesh自体の構成要素ではなく、座標系や姿勢を確認するための診断用描画Resourceである。

同じMeshであっても、Debug Axisの必要性はApplicationの利用目的によって異なるため、Asset固有の設定としてMesh Configに保持することは適切ではない。

そのため、Mesh Configから`create_axis`を廃止し、Applicationが必要に応じてRenderer Frontendの公開APIを呼び出すことでRuntime生成する方式とする。

生成したDebug Axis Meshの保持・解放および表示制御はCallerの責務とし、元のMeshやGeometryには保持させない。

これにより、Debug AABBとDebug Axisの生成方針を統一し、Native Asset Importを診断用Resourceの生成から独立させる。

### Rejected Alternatives

- **Local AABBのOptional保持を継続する。** 既に複数の用途で利用されていることを踏まえると、Optional保持による構造・設定の複雑化を維持する利点が小さい。
- **Mesh Configの指定に従ってMesh Import時にDebug AABB / Debug Axisを生成する。** Assetの構成情報とApplicationの診断要求が混在し、Import結果のOwnershipとLifetimeが複雑になるため採用しない。
- **本体MeshとDebug Meshを一体化したImport結果を導入する。** Debug Meshを独立したRuntime Resourceとして扱えば不要であり、既存Meshの単純な値型としての構造を維持する。

### Consequences / Supersession

2026-12-12以降のAABB関連Decisionおよび2026-12-29の「MeshのLocal AABB可視化に必要なLine Mesh生成をRenderer Frontendへ移管する」における、今回対象としたStatic GeometryのOptional Local AABB保持方針と生成要求の伝播契約を本Decisionで置き換える。

AABBの数値表現と可視化用Geometryの分離、Debug Meshの独立したResource Lifetime、通常のMesh描画経路の利用という既存方針は維持する。2026-12-19のDynamic Point Geometry / Meshに関するOptional Local AABB生成契約は変更しない。

STL ViewerおよびBroken Stone Slab Sceneは、本体MeshのImport後にDebug AABB / Debug Axisを明示的に生成し、Sceneが利用権を保持する構成とする。Model Frameworkにおける共有やCoordinate Binding、所有の具体設計は後続とする。

Native Asset File Formatは変更しない。既存のAsset仕様書およびConverterは廃止したDebug生成指定を含まないため、Format Versionの更新やGeometryの再変換は不要とする。

Debug Mesh再取得時に発生する不要なVertex生成の解消は、今回の生成責務の整理から分離し、後続のResource Manager API整理時に扱う。

### Implementation / Verification

`glce_source_context(20261230-072010).txt`の関連Sourceを静的確認した。対象Static GeometryのLocal AABB保持、Mesh Config Loaderからの生成指定廃止、および既存Sceneの明示的なDebug Mesh生成・解放経路を確認済み。添付されたAsset仕様書・Converterに廃止対象の指定がないことを確認し、実際のMesh Config修正については開発者の完了報告に基づく。本追記に伴う追加Source変更、Build / GPU実行、Commit結果の確認は行っていない。

---

## Decision: Model 3Dを型別Facadeで公開し、Config Loader・Mesh Map・Transform TreeをDomain内部へ閉じる

**Status:** Accepted / Partially Implemented  
**Date:** 2027-01-01  
**Scope:** TODO-015 / TODO-052 / TODO-084 Phase 3 / Model 3D Domain Boundary

### Decision

- 汎用Model Frameworkは `engine/model_3d/` に独立Domainとして配置し、Rendererの公開APIに依存する。Rendererからの逆依存およびModel Registryは導入しない。
- Untextured Model / Textured Modelは独立Vertical Sliceであり、型別Facade（`untextured_model.h/.c`、将来 `textured_model.h/.c`）をDomain直下に設ける。共通のResult Code等は従来の規則に沿いPublic側の `core/model_3d_types.h` に配置する。単一 `model_3d.h/.c` やUmbrella Headerを強制しない。
- Facadeが個体のMesh MapおよびTransform Treeを別々のObjectとして所有する。CreateではAsset指定に基づきConfigを一度Loadし、Map / Treeを生成後にConfigを破棄する。Destroyは両者のLifetimeを統括する。MapにTreeや初期Tree Templateを内包させない。
- Config Loader、Mesh Map、Transform TreeはDomain Privateとし、ApplicationはModelの公開Facadeを通じて生成・破棄・姿勢操作・描画要求追加・容量算定を行う。Map / Treeの内部構造や生成順を公開しない。Private Headerは実装側に置き、内部Struct共有の必要がない限り `internal/` を設けない。
- 個体ごとにMap / Treeを所有し、実Geometry / Material等の共有は既存Renderer側のRegistryとReference Countに委ねる。CPU側のMapを複数個体で共有する仕組みは実需要を確認してから検討する。
- Robot固有の関節意味・制御・入力、Camera / Light / Scene全体の表示制御・Render Packet LifecycleはApplicationに残す。
- Model Configは型別Asset（`.umesh_model`、Textured側 `.tmesh_model`）を選択し、座標定義とMesh Asset参照・Coordinate IDのBindingを一つのConfigとして保持する。個別Geometry / Material / TextureのFile解釈をModel Domainに持ち込まない。Debug Meshの生成・サイズ・表示はAsset Configに含めない。

### Context / Rationale

旧Application Model FrameworkではConfig、共有Resource Map、初期Tree、Model個体の操作とDraw Request反復がApplicationに流出していた。Map・Tree・Loaderを独立した責務として設計し直したが、独立モジュールの構築を利用者に意識させる必要はない。

Domain内部で責務を分離することと、外部への公開窓口を分割することは別問題である。FacadeにLifecycle統括と描画要求の窓口を集約しながら、型別Vertical Sliceと共通Moduleの分離を維持することで、Applicationの依存を減らし、内部構造変更を外部から隠蔽できる。

Facadeにまとめる際にMapへTreeを戻す案、Map CreateからTreeを複数Outputで生成する案、Domain全体を単一Headerへ集約する案も検討した。生成の利便性はFacadeで解決できるため、Mapの責務拡大や不要な共通型・集約Headerを採用する必要はない。Headerの公開は型別Facadeと共通Public型に限定し、C言語のAPI命名は所属Domain / 型別機能が明確になるよう維持する。

### Consequences / Supersession

2026-10-30以降のResource Mapによる初期Transform Tree Template所有・SceneでのTree Clone/Binding取得、および2026-12-25「ModelはMeshと座標階層を組み合わせる上位Domainとし、Rendererへ逆依存させない」の共有Map＋初期Tree所有案を、新Facade / 個体別Map・Tree所有へ置き換える。組立てとMesh Resource管理の分離、型別Mesh・Model、Rendererへの逆依存禁止、Resource Registryでの共有は維持する。

単一 `.glce_model` 維持という旧拡張子案は、型別Model Assetへ置き換える。Facadeの正確な公開API引数・形式仕様・Validation深さは該当実装で確定する。旧Application FrameworkはSample Robotを移行してから削除する。

## Decision: 固定TopologyのTransform TreeをCoordinate ID直接参照の配列で構成する

**Status:** Accepted / Implemented (局所実装)  
**Date:** 2027-01-01  
**Scope:** Model 3D / Transform Tree

### Decision

- Treeは連続したCoordinate配列を所有し、Coordinate IDを配列Indexと一致させる。入力IDは1〜N、順不同を許す。一意性と範囲により連番の成立を保証し、ID 0はTree生成時に暗黙生成する。Rootも通常の姿勢更新対象となる。
- Parent Coordinate IDを保持し、生成時に親の存在・全CoordinateからのRoot到達性・循環なしを検査する。不正な入力TopologyはInvalid Argumentとして拒否し、Recoverable FailureのCleanupを実行する。
- Local MatrixはT×R、角度はdegree、World Matrixは対象CoordinateからRootまで親を辿って合成する。Cloneは独立したTreeとRoot姿勢を持つ。
- Topologyは生成時に確定させる。固定Topologyなのでfirst-child / next-sibling等のPointer結合、NodeごとのAllocationやID検索は不要。Dynamic Reparenting・Cacheは必要性が具体化した段階で評価する。
- 外部数値のfinite検証はLoaderの受理時に行い、Treeへのコピー・姿勢SetterではTrusted Boundaryとして重複検査しない。Topologyの受理時検査と内部診断のResult validationは区別する。RELEASEで不要な診断を常時実行せず、Allocatorの汎用APIは変更しない。

### Rationale / Consequences

旧Pointer Treeは子・兄弟の走査やID探索を前提にしていた。今回の用途は固定座標階層と個体姿勢更新であり、ID直接参照と親Chainだけで必要な操作を成立させられる。構造・Allocation・探索を簡素化しながら、非連続・重複IDや循環参照を生成時に拒否できる。以前のTree表現選択は本Decisionの対象に限って置き換える。

## Decision: Debug AxisはScene所有のUnit Axis Meshを共有し、Modelの描画時に借用する

**Status:** Accepted / Implementation Deferred (初回Model・Scene移行後)  
**Date:** 2027-01-01  
**Scope:** Model 3D / Renderer Frontend / Scene / Debug Axis

### Decision

- Axisは座標系・姿勢の可視化であり、特定MeshのGeometryやAABBに従属するResourceではない。Mesh非依存の単位長X / Y / Z RGB Untextured Meshを生成・取得する共通API（名称候補 `renderer_frontend_unit_axis_mesh_create`）を整備する。基本形状・色・寸法比は従来のAxisを踏襲する。
- 必要なSceneが3本を一組として生成・取得し、利用権を保持する。ModelやMesh MapはAxis Meshを所有せず、同Sceneの単体Mesh・複数Modelが描画時に借用する。SceneはPacketが描画で消費されるまでRightを保持してからReleaseする。Renderer Registryが実Resourceを所有する既存契約は変えない。
- Geometryの生成と表示寸法の決定を分け、`axis_matrix = coordinate_world_matrix * uniform_scale(axis_length)` で描画時にScaleを適用する。ScaleはTree、通常Mesh、Debug AABBに影響させない。単体Meshでは従来のLocal AABB由来の寸法を維持し、Modelでは構成Meshから得たAxis候補寸法の最小値を共通表示長とする従来方針を継承する。具体的な70%規則の扱い・例外寸法・Root表示の範囲は後続実装時に確認する。
- Modelの既存公開 `render_packet_push` にScene所有の借用Axis Mesh配列（`const untextured_mesh_t axis_meshes_[3]` 相当）を追加する。NULLならAxisをPushしない。通常Mesh・AABBを含む一括Pushの窓口を維持し、Axis専用の公開Push APIを追加しない。
- Model内部ではTransform Treeの対象Coordinateを反復し、Meshを持たないTCP等も描画する。一つのCoordinateに複数MeshがBindingされてもAxisを重複Pushしない。World Matrixを取得し、既存 `render_packet_untextured_mesh_push` を利用する。Render PacketはMesh値と行列をコピーするだけで利用権を取得しない。Count算定では3本 × 表示対象Coordinate数を考慮する。
- AABBは幾何情報とその可視化を区別する従来方針を維持し、Debug AABB Meshは対応するMesh Mapが必要に応じて取得・保持する。Axis MeshだけをScene所有へ変更する。

### Rationale

既存Axis生成経路は元MeshのLocal AABBから寸法を決めて実寸Geometryを生成するが、座標系の表示寸法は描画時Uniform Scaleで表現できる。単位長の3本をSceneで共有すれば、Model個体や座標ごとの取得・解放、Axis Meshの配列をMapに持つ必要がなくなる。Global Builtin常設やAxis専用Registryは現段階で必要ない。

公開のAxis専用Pushを分ける案も検討したが、Sceneは1セットを渡すかNULLで表示を止めるだけでよい。通常のModel Pushに借用引数を追加する方が利用者が知るAPIを少なくできる。Modelが座標反復と姿勢合成を担うため、Facadeの情報隠蔽も維持できる。

### Consequences / Implementation Order

2026-12-30の「Static GeometryのLocal AABB保持を必須化し、Debug AABB / Debug Axisを独立したRuntime生成Resourceとする」のうち、Axis生成が入力Meshに依存する契約を本Decisionで置き換える。Local AABB必須化、Debug MeshのAsset Config指定廃止、Runtime生成・既存Mesh描画経路の利用は維持する。

1. AxisなしでModel 3Dを完成する。
2. Sample Robotを新Facadeに接続し、旧Application Model Frameworkを削除する。
3. Unit Axis関連APIを整備し、STL Viewerを新描画形式へ移行する。BrokenStoneSlab等の既存利用箇所も移行し、全利用箇所の移行後に旧Mesh依存Axis生成APIを廃止する。
4. Model 3DにAxis描画を追加し、Sample Robotで復旧・確認する。その後Textured Modelへ展開する。

今回の初回Model / Scene移行ではAxis描画をDone Gateから外す。既存Sceneの旧Axis APIは移行まで維持する。必要なScale Matrix生成・既存ShaderのUniform Scale時の描画、CountとPacket容量、Right Lifetimeを後続で検証する。Managerの再取得時の不要Vertex生成問題は別途Phase 5で扱う。

### Implementation / Verification

最新 `glce_source_context(20261231-230414).txt` ではConfig Loader、配列ベースTransform Tree、公開FacadeのOpaque型とMap / Tree所有Struct、Private Header配置を確認した。Mesh MapはCreate途中であり、Facadeの操作API・Scene接続・Axis新方式は未実装。旧Axis経路は残存している。以前のTree局所試験ではDEBUG / RELEASEで正常系・代表不正ID・Topology等を確認したが、最新全体Build / Link / Scene描画・Failure Injection・Commit / Merge結果は本追記では再検証していない。

---

## Decision: Modelの定義情報をRuntime状態から分離し、Model Descriptionとして公開する

**Status:** Accepted  
**Date:** 2027-01-02  
**Scope:** Model 3D / Public API / Ownership

### Decision

- ModelのCreateは、型別FacadeのOpaqueなModel Objectと、独立した公開 `model_description_t` を返す。Model DescriptionにはCoordinate IDとCoordinate Nameの組、およびMesh BindingごとのCoordinate IDとMesh Resource Nameの組を保持する。
- Coordinate NameはModel Assetの明示的な `[coordinate]` ごとに空でない `name` として必須記述する。暗黙Root ID 0の名前はFileで定義しない。`[mesh]` の `name` はBinding固有の識別名ではなく、参照するMesh AssetのResource Nameである。
- Model DescriptionはConfigから記述情報を複製した独立Objectとする。Config / Mesh Map / Transform TreeのPointerや内部表現、Renderer Resourceの利用権を外部へ露出させない。暗黙Root ID 0はAssetに定義されるCoordinateではないため、Coordinate Descriptionの列挙に含めない。
- ApplicationがModelとModel Descriptionの両ObjectのLifetimeを管理する。Model Descriptionは必要な情報を取得した時点で `model_description_destroy()` により独立して破棄できる。ModelのRuntime状態およびResource利用権はModel自身に保持し、DescriptionのLifetimeへ依存させない。
- Modelの姿勢操作はCoordinate IDを用いる。Model Descriptionの情報を保持し続けることや、毎Frameの文字列検索を要求しない。

### Context / Rationale

Model Assetを外部定義に移行すると、ApplicationにはどのCoordinateが操作対象であり、どのMeshがどのCoordinateに属するかを把握する手段が必要となる。一方で、そのためだけにConfig / Mesh Map / Transform Treeを公開したり、ModelのRuntime Objectへ定義文字列を永続保持したりすると、Modelの内部表現とApplicationの結合が強くなる。

生成時に利用できる独立したDescriptionとして定義情報を公開すれば、Applicationは必要な情報の選択と保持を自ら行える。姿勢制御にはIDを使用し、Model内部ではID直接参照と固定Topologyという既存の設計を維持できる。生成元であるConfigは一時Objectのままとなり、Runtime状態と定義情報のLifetimeを切り離せる。

### Consequences / Supersession

2027-01-01の「Model 3Dを型別Facadeで公開し、Config Loader・Mesh Map・Transform TreeをDomain内部へ閉じる」を補足する。Facadeによる個体別Map / Treeの所有と内部Moduleの非公開は維持する。Model Descriptionは内部ObjectへのGetterやModel Registryに代わるものではなく、外部利用に必要な定義情報の公開契約である。

---

## Decision: Model固有Coordinateの意味解決と制御をApplicationの責務とする

**Status:** Accepted  
**Date:** 2027-01-02  
**Scope:** Model 3D / Application / Sample Robot / Semantic Ownership

### Decision

- EngineのModel 3DはCoordinate IDによるTranslate / Rotationの設定とWorld Matrixの取得を提供し、特定の機械・Robotに固有の関節の意味、必須Coordinate Name、可動範囲、Animation等を規定しない。
- ApplicationはModel Descriptionに含まれるCoordinate Nameを用いて、用途に必要なCoordinate IDとの対応を生成時に解決し、必要なIDを保持する。Sample Robotでは `base_yaw`、`shoulder_pitch`、`elbow_pitch`、`wrist_roll`、`left_finger`、`right_finger`、`tcp` を利用する。
- 明示的なCoordinateには空でないNameを要求するが、その具体的な文字列の意味は規定しない。一意性をEngineの共通契約として要求しない。Application固有の必須Nameの存在および曖昧な重複は、そのNameを意味的に消費するApplicationが検証する。
- Model全体の配置・姿勢には暗黙のRoot Coordinate（ID 0）を使用する。配置のためだけにAssetへ余分なCoordinateを定義する必要はない。関節のLocal Transformとは分離して操作する。

### Context / Rationale

外部Assetにおける任意のCoordinate IDをApplication固有の固定値にすると、Assetの座標番号変更がRobot制御実装へ波及する。逆にRobotの意味をEngineへ移すと、汎用Model機能に用途固有の知識が混入する。

名前はApplicationとAssetの意味的な接点、IDはRuntime操作の識別子とすることで、用途固有の制御をApplicationに閉じ、Engineは汎用の階層と姿勢操作に専念できる。名前の要求・重複の検査も意味を所有するApplicationが担当する。Model全体の配置に暗黙Rootを利用することで、Robotの用途固有座標と配置用の共通座標を混同しない。

### Consequences / Supersession

2027-01-01のModel 3D Facade / Transform Tree Decisionを補足する。固定Topology、IDによる直接参照、個体独立のTransform、型別Facadeの分離は維持する。
