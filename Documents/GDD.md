# 《刻印回廊》游戏设计文档 (GDD)

引擎版本: Unreal Engine 5.3  
核心框架: GAS (Gameplay Ability System)  
项目类型: 3D 动作 Rogue-like  
开发者: Koiro  
版本: v2.2（2026-12-27，按当前实现整理；过程文档已并入本文档）

---

## 目录

- [1. 游戏概述](#1-游戏概述)
  - [1.1. 概念](#11-概念)
  - [1.2. 核心目标](#12-核心目标)
  - [1.3. 设计目标](#13-设计目标)
  - [1.4. 技术栈概览](#14-技术栈概览)
- [2. 核心玩法](#2-核心玩法)
  - [2.1. 核心循环](#21-核心循环)
  - [2.2. 双段波次结构](#22-双段波次结构)
  - [2.3. 刻印系统](#23-刻印系统)
    - [2.3.1. 刻印基础概念](#231-刻印基础概念)
    - [2.3.2. 槽位架构](#232-槽位架构)
    - [2.3.3. 库容管理](#233-库容管理)
    - [2.3.4. 顿悟融合机制](#234-顿悟融合机制)
    - [2.3.5. 词条系统](#235-词条系统)
    - [2.3.6. 槽位配置与瞬切](#236-槽位配置与瞬切)
    - [2.3.7. 残响图鉴与初始池](#237-残响图鉴与初始池)
  - [2.4. 敌人系统](#24-敌人系统)
    - [2.4.1. 小怪](#241-小怪)
    - [2.4.2. 刻印怪](#242-刻印怪)
    - [2.4.3. 信息素机制](#243-信息素机制)
    - [2.4.4. 抗性机制](#244-抗性机制)
  - [2.5. 基础战斗属性](#25-基础战斗属性)
  - [2.6. 视角与操作](#26-视角与操作)
  - [2.7. 玩家体验节奏](#27-玩家体验节奏)
  - [2.8. 流程控制](#28-流程控制)
  - [2.9. 关卡配置与数值平衡](#29-关卡配置与数值平衡)
- [3. 刻印系统设计](#3-刻印系统设计)
  - [3.1. 刻印结构](#31-刻印结构)
  - [3.2. 蓄力系统](#32-蓄力系统)
  - [3.3. 事件系统](#33-事件系统)
  - [3.4. 数据化时间轴与连段](#34-数据化时间轴与连段)
  - [3.5. 输入管线](#35-输入管线)
  - [3.6. 伤害、状态与受击管线](#36-伤害状态与受击管线)
  - [3.7. 生成物与位移](#37-生成物与位移)
  - [3.8. 工具函数](#38-工具函数)
  - [3.9. 刻印制作流程](#39-刻印制作流程)
- [4. AI 系统设计](#4-ai-系统设计)
  - [4.1. 小怪行为](#41-小怪行为)
  - [4.2. 刻印怪七标签分层决策](#42-刻印怪七标签分层决策)
  - [4.3. 行为标签定义](#43-行为标签定义)
  - [4.4. Boss 特异化](#44-boss-特异化)
- [5. 环境与表现系统](#5-环境与表现系统)
  - [5.1. 场景结构](#51-场景结构)
  - [5.2. 环境异化系统](#52-环境异化系统)
  - [5.3. 视觉反馈规范](#53-视觉反馈规范)
  - [5.4. 刻印灰盒表现（C++）](#54-刻印灰盒表现c)
- [6. 技术架构](#6-技术架构)
  - [6.1. 项目结构](#61-项目结构)
  - [6.2. C++/蓝图分工](#62-c蓝图分工)
  - [6.3. 核心类设计](#63-核心类设计)
    - [6.3.1. UGlyphInventoryComponent（库容管理）](#631-uglyphinventorycomponent库容管理)
    - [6.3.2. UGlyphBase（刻印基类）](#632-uglyphbase刻印基类)
    - [6.3.3. UAttributeSet（属性集）](#633-uattributeset属性集)
    - [6.3.4. 敌人类拆分](#634-敌人类拆分)
    - [6.3.5. 融合刻印 UC_FusedGlyph](#635-融合刻印-uc_fusedglyph)
    - [6.3.6. 信息素 FPheromoneData / AC_GameState](#636-信息素-fpheromonedata--ac_gamestate)
    - [6.3.7. 流程与关卡 AC_GameMode / C_GameFlow / C_LayerBalance](#637-流程与关卡-ac_gamemode--c_gameflow--c_layerbalance)
    - [6.3.8. 存档 UGlyphSaveGame](#638-存档-uglyphsavegame)
    - [6.3.9. UI 控件、测试关卡与调试](#639-ui-控件测试关卡与调试)
  - [6.4. 数据驱动配置](#64-数据驱动配置)
    - [6.4.1. 刻印生成物上下文 FGlyphSpawnActorContext](#641-刻印生成物上下文-fglyphspawnactorcontext)
    - [6.4.2. 刻印蓄力上下文 FGlyphChargeContext](#642-刻印蓄力上下文-fglyphchargecontext)
    - [6.4.3. 刻印配置上下文 FGlyphConfigurationContext](#643-刻印配置上下文-fglyphconfigurationcontext)
    - [6.4.4. 刻印事件上下文 FGlyphEventContext](#644-刻印事件上下文-fglypheventcontext)
    - [6.4.5. 词条 FGlyphAffix](#645-词条-fglyphaffix)
    - [6.4.6. 信息素 FPheromoneData](#646-信息素-fpheromonedata)
    - [6.4.7. 槽位预存 FGlyphSlotPreset](#647-槽位预存-fglyphslotpreset)
    - [6.4.8. 数据表与数据资产分工](#648-数据表与数据资产分工)
  - [6.5. UI 架构](#65-ui-架构)
- [7. 开发计划](#7-开发计划)
  - [7.1. 开发里程碑](#71-开发里程碑)
  - [7.2. 刻印清单与实现阶段](#72-刻印清单与实现阶段)
  - [7.3. Demo 范围](#73-demo-范围)
  - [7.4. 当前实现状态](#74-当前实现状态)
- [8. 验收清单](#8-验收清单)
  - [8.1. 功能验收](#81-功能验收)
  - [8.2. 技术验收点](#82-技术验收点)
- [9. 附录](#9-附录)
  - [9.1. 术语表](#91-术语表)
  - [9.2. 设计决策记录](#92-设计决策记录)
    - [9.2.1. 刻印设计](#921-刻印设计)
    - [9.2.2. 刻印基类使用 UObject 而非 AActor](#922-刻印基类使用-uobject-而非-aactor)
    - [9.2.3. 工具函数以基类成员函数提供而非独立组件](#923-工具函数以基类成员函数提供而非独立组件)
    - [9.2.4. 功能槽 Ability 作为执行壳](#924-功能槽-ability-作为执行壳)
    - [9.2.5. AbilityTask C++ 中转方案（历史）](#925-abilitytask-c-中转方案历史)
    - [9.2.6. 变位影响本位的配置预处理与事件机制](#926-变位影响本位的配置预处理与事件机制)
    - [9.2.7. 蓄力系统设计](#927-蓄力系统设计)
    - [9.2.8. 元属性伤害处理架构](#928-元属性伤害处理架构)
    - [9.2.9. 小怪不套用三槽架构](#929-小怪不套用三槽架构)
    - [9.2.10. 顿悟不可攒、触发即用](#9210-顿悟不可攒触发即用)
    - [9.2.11. 本版技术方案决策（2026-11-28）](#9211-本版技术方案决策2026-11-28)
    - [9.2.12. 实施期口径（2026-12）](#9212-实施期口径2026-12)
  - [9.3. 问题修复记录](#93-问题修复记录)
    - [9.3.1. AbilityTask 激活与清理问题](#931-abilitytask-激活与清理问题)
    - [9.3.2. 第一次播放蓄力蒙太奇无动画](#932-第一次播放蓄力蒙太奇无动画)
    - [9.3.3. 2026-12 修复记录摘录](#933-2026-12-修复记录摘录)
  - [9.4. 待确认事项](#94-待确认事项)
  - [9.5. 已知遗留项](#95-已知遗留项)

---

## 1. 游戏概述

### 1.1. 概念

将技能搭配转化为语法组合的动作 Rogue-like。同一枚刻印放在不同槽位不同位置会生成完全不同的技能，玩家在 8 格库容限制下通过位置决定效果的逻辑构筑自己的技能体系，以应对配置会动态适应玩家策略的敌人。

战斗分为双段：小怪波以俯视角割草积累信息素与刻印词条，Boss 波以第三人称越肩对抗由信息素喂养出的刻印怪，击败后顿悟强化构筑，坠落更深一层。"玩家喂什么，就打什么"——信息素喂养与抗性趋同机制迫使玩家在不同套路之间切换。

### 1.2. 核心目标

跑通"刻印组合→技能生成→战斗→信息素反馈→刻印怪生成→顿悟强化"全链路；八格有限库容配合三槽两位格与融合机制，在容量限制下提供丰富的构筑选择；信息素驱动刻印怪配置随玩家行为变化，每局对战逻辑不同；残响图鉴解锁初始池选项，使每局游戏有积累感。

### 1.3. 设计目标

- **高策略深度**：八格库容配合三槽两位格的位格系统及融合机制，组合空间极大。
- **动态重复可玩性**：信息素喂养驱动刻印怪配置变化，每局对战逻辑不同。
- **自平衡生态**：信息素喂养与抗性趋同双重机制，玩家喂什么就打什么；库容广度是抗性对策，逼玩家保持类型覆盖，防止单一套路通吃。
- **跨局成长**：残响图鉴解锁初始池选项，每局有积累感。
- **刷宝与语法共存**：词条随深度成长提供即时回报，刻印语法保证构筑独特性。

### 1.4. 技术栈概览

| 模块 | 技术选型 | C++/蓝图分工 |
|---|---|---|
| 核心框架 | GAS (Gameplay Ability System) | C++ 框架 |
| 角色逻辑 | 继承自 ACharacter | C++ 基类 + 蓝图子类（BP_C_PlayerCharacter） |
| 刻印系统 | UObject 基类 + 12 个 C++ 刻印类 + 3 个功能槽 Ability | C++ 核心；蓝图子类仅覆盖表现/默认值 |
| 技能效果 | 数据化时间轴 + Ability + Effect | C++ 核心；伤害 GE 等资产在 `Content/Game/AbilitySystem` |
| 词条系统 | `DT_Affix` + `FGlyphAffix` + SaveGame | C++ |
| 信息素系统 | `FPheromoneData` + 权重抽取 + 抗性计算 | C++ |
| 敌人 | C++ 小怪 / 刻印怪类 + 几何体外观 | C++ |
| 双视角系统 | 相机组件 + 输入模式切换 | C++ |
| 灰盒表现 | GreyVfx（C++ 参数化特效 Actor + MID） | C++；编辑器只保留 3 个材质 |
| UI | UMG 纯 C++ 控件树 | C++ |
| 存档 | SaveGame（`UGlyphSaveGame`） | C++ 序列化 |

---

## 2. 核心玩法

### 2.1. 核心循环

```
启动 → 开始界面（进入循环 / 残响图鉴 / 退出游戏）
  → 进入循环 → 初始池选择（默认 4 枚四选一；其余 8 枚按对应刻印自身残响 ≥5 解锁）→ 起手只发所选 1 枚
  → 5s 装配窗口（打开刻印库面板时倒计时暂停）
  → 小怪波（俯视角割草，击杀累积信息素与击杀归因，40% 概率爆刻印，5% 概率触发顿悟）
  → 小怪波清剿完成
  → Boss 转场（0.5s，可跳过）→ 3s 延迟
  → Boss 波（越肩视角，吸收本层全部信息素并归零，生成刻印怪，对抗）
  → 击败 Boss 必触发顿悟（融合 / 升级 / 跳过）
  → 坠落更深一层（LayerStart 1s 延迟 → 下一层小怪波）
  → 第 5 层通过 → 通关结算；任意阶段死亡 → 死亡结算
  → 结算界面（残响收获；库存全部刻印转残响）→ 回到开始界面 / 再来一局
```

- 初始池与残响规则见 2.3.7；流程阶段与计时见 2.8；五层数值见 2.9。
- 每层结束（Boss 击败后）的顿悟在坠落前结算；小怪波中触发顿悟时只暂停当前波次，完成后恢复。
- 死亡/通关时先做「库存刻印 → 残响」转换，再生成结算数据。

### 2.2. 双段波次结构

每层战斗分为两个阶段：

**小怪波（俯视角）**
- 玩家以俯视角进行割草式战斗，普攻 / 技能 / 位移均手动（按下沿触发，按住不自动连发）。
- 小怪为经过设计的固定怪物（4 种：近战 / 远程 / 冲锋 / 自爆），拥有固定行为与外貌，不套用玩家三槽架构。
- 击杀小怪时累积信息素，按击杀所用伤害的元素属性（Fire / Water / Wind / Soil）记录，并记录造成击杀的刻印与放置槽（槽位 + 位格）。
- 击杀小怪有 40% 概率爆出刻印（`GlyphBalance::MobGlyphDropChance = 0.4`，可调），刻印由随机语法与随机词条组成。
- 击杀小怪有 5% 概率触发顿悟（`MobEpiphanyChance = 0.05`，可调）。
- 小怪波清剿完成后触发 Boss 转场。

**Boss 波（第三人称越肩）**
- 切换为第三人称越肩视角（0.5s 相机插值，可跳过），三槽全手动。
- 进入 Boss 波先吸收本层全部信息素并归零，延迟 3 秒（`BossSpawnDelay`）后生成 Boss，作为喂养材料生成刻印怪。
- 刻印怪复用玩家完整的三槽架构，配置由刻印池随机生成，向玩家信息素偏好趋同。
- 刻印怪抗性按被吸收信息素中该伤害类型的占比决定，占比越高抗性越高。
- 外观以发光颜色体现信息素与抗性，体型体现刻印数与大类型，具体刻印在战斗中揭示。
- 击败 Boss 必触发顿悟。
- 初版实现单只；"概率多只稍弱"作为扩展未实现。

**转场**
- Boss 转场持续 0.5s（相机插值 + 界面/输入模式切换，可跳过；跳过不影响 3s 生成延迟）；层间坠落 0.5s。

### 2.3. 刻印系统

#### 2.3.1. 刻印基础概念

刻印是构筑的基础单元。每枚刻印是继承 `UC_GlyphBase` 的 C++ 类（UObject 子类），内置 12 枚 C++ 刻印类；可再以蓝图子类覆盖表现与默认值（不覆盖逻辑）。每枚刻印同时包含本位和变位两套行为逻辑。本位（Base）是技能的核心行为骨架，界定"做什么"，在关键生命周期节点发出事件。每枚刻印为三个功能槽（普攻/技能/位移）各设计一套本位逻辑，分别对应不同的释放方式和数值强度。变位（Variant）是技能的修饰行为模块，在激活前修改本位的运行配置，或接收本位发出的事件执行增量逻辑。

刻印由"语法 + 随机词条"组成：语法决定本位与变位的行为范式，词条为数值附魔（详见 2.3.5）。

变位对本位的修饰采用"激活前配置修改 + 事件挂载增量逻辑"两层机制，另有槽位常驻被动：

- **激活前配置修改（主要方式）**：功能槽激活时，InventoryComponent 先取本位刻印的 `FGlyphConfigurationContext` 作为 `RunningConfiguration`，再调用变位的 `PreProcessContext(SlotType, Context)` 修改这份运行配置（伤害、碰撞尺寸、生成物数量/速度、效果持续时间、位移系数、蓄力段参数等），最后才执行本位。本位只读取运行配置，不知道变位存在。有多个变位来源（融合）时按路由顺序依次应用。
- **激活前准备**：变位可通过 `PreActivate` 在正式执行前做状态准备（如建立临时效果、监听事件）。
- **事件挂载增量逻辑（次要方式）**：变位通过 `BaseEventReceived(EventType, Context)` 监听本位广播的 `OnCast / OnSpawn / OnTravel / OnHit / OnFinish` 事件，执行额外逻辑（如命中后追加 DOT、生成爆炸、播放特效），不修改事件上下文，也不修改本位已经读取的数值。
- **槽位常驻被动（槽位效果）**： `ApplySlotEffect / RemoveSlotEffect` 虚函数，由库存 `BindGlyph / UnbindGlyph` 在刻印装入 / 移出放置槽时调用；用于"位于变位槽期间一直生效"的被动（如轻风变位移速 +10/12/15%、岩片变位移速 ×0.90/0.88/0.85 且 L3 常驻减伤 15%）。此类效果不进配置上下文，不随执行结束移除，移出槽位即失效。
- **管理层覆盖（暂不实现）**：极端情况下由 InventoryComponent 判断是否由变位接管执行；当前阶段不实现，待有真实需求再引入。

变位逻辑只做一套，通用于三个功能槽；变位刻印的 `GlyphType`（AttackVariant / SkillVariant / MoveVariant）标识其所在功能槽，事件响应与预处理时据此分支。

核心机制为"配置预处理 + 事件驱动"：本位在生命周期关键节点广播事件，变位监听并响应；本位不持有变位引用，也不为变位预留逻辑分支，两者通过运行配置与事件通信解耦。

设计原则：每枚刻印的本位逻辑和变位逻辑写在同一个 C++ 类中；每枚刻印独立设计，不复用整枚刻印的逻辑，只复用工具函数。

#### 2.3.2. 槽位架构

角色拥有三个功能槽，每个功能槽由两个位置组成。槽位一放置的刻印表现本位效果，槽位二放置的刻印表现变位效果。若某位置为空，则使用默认基础能力（普攻为近战挥击，技能为空，位移为翻滚）。

三个功能槽各自承担不同的战斗职能。普攻槽为基础输出循环，伤害较低、冷却短或无冷却。技能槽为高收益爆发技能，伤害高、冷却长，可能附带额外效果。位移槽为生存或机动技能，以位移为主体，可能附带伤害或效果。位移槽决定基础移动方式。

同一枚刻印放入不同功能槽时执行不同的本位逻辑。变位逻辑不区分功能槽，统一修饰当前槽位的本位效果。例如炎弹的变位效果为"命中后生成燃烧区域"，无论刻印放在普攻槽、技能槽还是位移槽，都会在命中或位移结束时生成燃烧区域。

同一枚刻印本位与变位互换会产生本质相异的技能表现，放在不同功能槽效果也不同。

实现说明：三个功能槽 Ability（Attack/Skill/Move，资产 `BP_GA_Attack / BP_GA_Skill / BP_GA_Move`，C++ 基类 `UC_GameplayAbility`）是游戏仅有的 GameplayAbility 类。它们不包含业务逻辑，仅作为 GAS 的激活入口，将执行权转交给 InventoryComponent 和刻印。所有刻印的差异化逻辑在 C++ 刻印类中独立实现，通过 `OwningAbility` 调用 GAS 功能。

#### 2.3.3. 库容管理

库容上限恒定为 8 格，只存不同刻印。同一时刻，库容中只能存在同一刻印类（如 `UC_Glyph_FireScar`）的一个实例。

**获取刻印**：击杀小怪有概率爆出刻印，刻印由随机语法与随机词条组成。库满时获取新刻印须永久舍弃一枚现存刻印（或取消获取，不入库也不转残响）。

**重复获取（整枚二选一）**：重复获取同一刻印不触发升级，而是触发整枚二选一——保留旧刻印（当前等级与旧词条）或换新刻印（新刻印固定为 1 级，携带新词条）。被放弃的刻印转化为残响录入图鉴。

**等级晋升**：等级晋升只能通过顿悟，上限三级。刻印等级只影响技能倍率与表现，不改变词条（C++ 刻印使用三级 `LevelConfigurations` 表，取本级配置，不乘等级倍率）。新获取的刻印从 1 级开始；融合刻印继承主源等级。

**残响来源**：舍弃、替换以及二选一中被放弃的刻印均转化为残响录入图鉴；游戏结束（死亡/通关）时库存全部刻印也转残响（见 2.3.7）。残响是重复获取的固定收获，代表对该刻印的印象。

应对刻印怪抗性的核心是库容的广度——八格尽量覆盖不同伤害类型与行为范式，使抗性趋同某类型时仍有其他类型可用。爆装时的取舍、重复获取的整枚二选一、顿悟的融合与升级，都是库容管理的决策。

#### 2.3.4. 顿悟融合机制

顿悟不可攒，触发即用，可跳过。击杀小怪有约 5% 概率触发（可调）；击败 Boss 必触发。

顿悟时三选一：

- **融合**：选择两枚同级刻印，指定其中一枚为主源，融合为一枚融合刻印。融合刻印占用 1 个库容格，不可再融合或升级。
  - **行为构成**：融合刻印 = 主源的本位逻辑 + 副源的变位逻辑。主源决定三个功能槽的本位行为与等级；副源只贡献一套变位逻辑，其本位逻辑不保留；主源的变位逻辑与副源的词条不保留。
  - **主源选择**：顿悟界面先选择主源，再选择另一枚同级、不同刻印的副源。
  - **等级 / 词条**：融合刻印等级与词条 = 主源；不可再升级。
  - **名称**：显示名为「主源名+副源名」（如「火痕+燃屑」）；数据层 `GlyphID` 为 `Main+Secondary`（如 `FireScar+EmberShard`）。
  - **残响**：主动舍弃融合刻印时按主源 + 副源各 +1 残响；游戏结束转换同样按主源 + 副源各 +1；源刻印融合本身不转残响。
- **升级**：将一枚未满级、未融合的刻印提升一级（作为重复获取之外的唯一升级途径，上限三级）。
- **跳过**：放弃本次顿悟。

融合的价值在于将两枚刻印的功能压缩进一枚的空间，释放库容和槽位，实现构筑的纵向突破。

**融合参与槽位路由**（`UC_GlyphInventoryComponent::ResolveSlotRouting`，激活 / 绑定 / 解绑共用）：

| 放置 | 执行本位 | 变位来源（按 `PreProcessContext` 与事件绑定顺序） |
|---|---|---|
| 普通本位 + 普通变位 | 本位 | 槽位变位 |
| 普通本位 + 融合变位 (M,S) | 本位 | M → S |
| 融合本位 (M,S) | M | S |
| 融合本位 (M,S) + 普通变位 V | M | S → V |
| 融合本位 (M1,S1) + 融合变位 (M2,S2) | M1 | S1 → M2 → S2 |

- 融合作为本位时，槽位变位仍可再放普通变位；融合作为变位时，绑定单元 1、2 两套变位（单次执行最多 3 个变位来源）。
- 每个变位来源单独写 `OwningAbility` / `RunningConfiguration` / `PreActivate`，均保留 `Cooldown / BaseTags` 写入保护。

#### 2.3.5. 词条系统

刻印附带随机词条，词条为数值附魔，与刻印等级分离，随层数分段成长，越深爆出的词条数值越高。Demo 阶段每枚刻印 1 条词条，词条池仅属性类。

- 刻印等级只影响技能倍率与表现，不改变词条。
- 词条池仅属性类，共 6 类：`Damage`（伤害加成）、`CooldownReduction`（冷却缩减）、`CollisionSize`（碰撞/范围加成）、`SpawnActorDamage`（生成物伤害加成）、`EffectTime`（效果时间加成）、`MoveFactor`（位移距离加成）。
- 词条由"词条类型 + 数值 + 档位"组成：`FGlyphAffix{ AffixType, Value, Tier }`；词条池配置在 `DT_Affix`（6 类 × 3 Tier = 18 行，`FGlyphAffixRow{ AffixType, Tier, MinValue, MaxValue }`，`Value` 为小数百分比）。
- 档位按层：1~2 层 Tier 1、3~4 层 Tier 2、5 层及以上 Tier 3（`GetAffixTierForLayer`）；同 Tier 内所有行等概率，`Value ∈ [MinValue, MaxValue]` 均匀随机。
- 玩家掉落与 Boss 刻印都按当前层 Tier 滚 1 条；融合结果继承主源词条（副源词条不保留）。
- 词条不进入 AttributeSet；在生成 `RunningConfiguration` 时并入数值，顺序固定为：三级表取本级配置 → 词条 → 各变位 `PreProcessContext` → 钳制 →（运行时）蓄力结算后再钳制。

#### 2.3.6. 槽位配置与瞬切

槽位配置指三槽两位格放哪些刻印、怎么摆。刻印来自当前库容，同一套库容可摆出不同技能组合。

- 当前实现只保存 **一套预设**：记录 6 个放置位对当前库容刻印实例的引用。
- **「保存为瞬切」**：把当前 6 槽存为预设（再次保存直接覆盖），不切换、不触发冷却。
- **Q 瞬切（`QuickSwitchPreset`）**：**当前搭配 ↔ 预设互换**。
  - 尚无预设时：先把当前搭配保存为预设（提示「已保存当前搭配为瞬切（再按 Q 切换）」），不切换、不触发冷却；
  - 已有预设时：校验（引用仍在库容、未被融合或舍弃、未重复占槽；失败则拒绝并保留当前）→ 快照当前 6 槽 → 应用原预设（解绑 → 清槽 → 原子写入 → 重绑 → 广播）→ 把快照写回预设 → 冷却 5 秒。
  - 再按 Q 即换回；不会产生重复记录。
- 冷却 5 秒（`PresetCooldownSeconds = 5`，Q 与应用共用），冷却中拒绝并提示剩余秒数。
- Q 接入 `AC_PlayerController::PlayerTick` 键位轮询（`IsInputKeyDown(EKeys::Q)` 边沿，与 Shift 冲刺同方式，无新输入资产）；开始 / 死亡 / 通关阶段、暂停（模态弹窗）、库存菜单打开、测试关卡不响应；结果经 `UC_UIComponent::ShowNotice` 显示 HUD 提示。
- 槽位与库容可随时调整，全战斗可用，但无时停，玩家须自行确保安全。
- 开库为半透明侧边栏，可见战场、可移动、不可攻击。
- 波间怪物生成动画与层间坠落动画是更安全的调整窗口。
- 初始一套，后续可提升（扩展规划）。

#### 2.3.7. 残响图鉴与初始池

舍弃、替换、二选一中被放弃的刻印，以及游戏结束时的库存刻印，均转化为残响录入图鉴。残响是重复获取的固定收获，代表对该刻印的印象。

**残响来源（当前实现）**
- 主动舍弃 / 替换 / 重复二选一被放弃：该刻印按其 `GlyphID` +1；融合刻印按主源 + 副源各 +1。
- 游戏结束（进入 `PlayerDeath` / `Victory`、生成结算数据之前）：库存所有刻印转残响——普通刻印各 +1，融合刻印主源 + 副源各 +1；逐个 `AddResonance` 并触发初始池解锁检查；计入结算「残响收获」。
- 融合操作本身不产生残响（源刻印从库容移除后由融合对象持有）。

**初始池（开局四选一 + 解锁）**
- 默认 4 枚（刻印表最旧的 4 枚，`UnlockResonance = 0`）：**火痕 FireScar（火）/ 露珠 Dewdrop（水）/ 轻风 Zephyr（风）/ 沉砾 Gravel（土）**。
- 其余 8 枚（燃屑 / 浸润 / 间隙 / 岩片 / 潮雾 / 回音 / 连烽 / 陶俑）：需**对应刻印自身残响 ≥ 5** 解锁（`GlyphBalance::InitialPoolUnlockResonance = 5`）。
- 起手只发所选的 1 枚；其余刻印通过击杀小怪掉落获得。
- `UnlockedInitialPool` 为派生缓存，由 `RefreshInitialPoolUnlocks` 按自身残响重算；不达标的旧解锁记录会被回收。

**图鉴与存档**
- 残响图鉴：展示已解锁残响与初始池选项（锁定项显示「需自身残响 5」），并提供「清理存档」（二次确认 → 清空残响 / 初始池解锁 / 提示标记并写盘）。
- 存档 `UGlyphSaveGame`（SaveGame，槽位 `GlyphMeta`）只存跨局数据：`Resonance`（GlyphID → 累计残响）、`UnlockedInitialPool`、`bHintsSeen`；`SaveVersion = 1`，缺失 / 类型不符 / 版本不符时回退默认值。

### 2.4. 敌人系统

#### 2.4.1. 小怪

小怪是经过设计的固定怪物，拥有固定行为与外貌，不套用玩家三槽架构，不参与标签决策查询。实现上使用独立的小怪类 `AC_SmallMobCharacter`（4 个 C++ 子类见下），与刻印怪共享敌人基类 `AC_EnemyBase`，不持有 `UC_GlyphInventoryComponent`。

| 类型（类） | 行为 | 伤害 | 移速 | 备注 |
|---|---|---|---|---|
| 近战·追击（`AC_SmallMobMelee`） | 贴近 → 前摇 0.35s → 跃起扑击（橙色碰撞球半径 0.75m，距离 ≤2.6m，高 0.7m，0.35s）→ 后摇 0.35s | 8 | 560 | 攻击间隔 1.5s，近战距离 1.8m |
| 远程·射手（`AC_SmallMobRanged`） | 保持 500~800 → 瞄准 0.4s → 单发投射物（12m/s） | 6 | 400 | 攻击间隔 1.5s |
| 冲锋·蛮牛（`AC_SmallMobCharger`） | 7m 内锁定方向蓄力 0.6s → 直线冲锋 8m（16m/s，命中半径 1.2m）→ 撞墙硬直 1.5s | 12 | 600 | 攻击间隔 2.5s |
| 自爆·囊泡（`AC_SmallMobBomber`） | 进入 1.5m 或被击杀 → 引信 0.5s → 半径 2.5m 爆炸 | 10 | 700 | 被击杀也会引爆 |

- 行为在 C++ Tick 用轻量状态机实现（Chase → Windup → 出手 / 冲锋 / 引信 → Recover / Stagger），群体分离；前摇统一红色预警（近战弧 / 远程瞄准线与冲锋直线 / 自爆环）。
- 外观用引擎 BasicShapes + 灰盒 Opaque 材质在 C++ 搭（不依赖骨骼网格），按类型着色；头顶 C++ 屏幕空间血条。
- 击杀小怪时按击杀归因记录信息素（元素 + 刻印 + 放置槽），并按 GameMode 概率触发掉落 / 顿悟（见 2.2）。
- 小怪可被减速 / 禁锢 / 击退等状态影响移速与伤害乘区；失明 / 嘲讽 / 隐身不改变其行为（见 9.5）。
- 具体行为与数值见 4.1；当前各层小怪配比见 2.9。

#### 2.4.2. 刻印怪

刻印怪是 Boss 波特有的敌人，复用玩家完整的三槽架构（普攻/技能/位移），配置由刻印池随机生成。实现上使用独立的刻印怪类 `AC_GlyphMonsterCharacter`，与固定小怪共享敌人基类，持有完整的 `UC_GlyphInventoryComponent`。

- 配置向玩家信息素偏好趋同：含相同元素标签的刻印获得三倍抽取权重；各放置槽按玩家击杀归因加权（见 2.4.3）。
- 抗性按被吸收信息素中该伤害类型的占比决定，占比越高抗性越高。
- 外观以发光颜色体现信息素与抗性；体型体现刻印数与大类型；具体刻印在战斗中揭示。
- 初版单只；支持"概率多只稍弱"作为后续扩展（未实现）。

**体型与功能槽规则**：

| 体型 | 功能槽位数 | 解锁规则 | 生命倍率 |
|---|---|---|---|
| 小型 | 1~2 | 普攻必开，技能 50% 概率 | ×1.0 |
| 中型 | 2~3 | 普攻+技能必开，位移 50% 概率 | ×1.6 |
| 大型 | 2~3 | 普攻+技能必开，位移 50% 概率 | ×2.8 |
| 巨型 | 3 | 三槽全开 | ×4.5 |

功能槽解锁优先级：普攻 > 技能 > 位移，保证任意敌人都能攻击。Boss 实际 HP = 100（`GE_Init` 基础生命）× 层 `BossHealthScale` × 体型倍率。

**变位槽（当前实现）**：

| 层数区间 | 变位解锁状态 |
|---|---|
| 1~4 层 | 全部敌人无变位 |
| 5 层 | 第 5 层 `bEnableVariantSlot = true`：**大型 / 巨型**额外抽 1 个普攻变位槽（`AttackVariant`），与功能槽同池无放回抽取 |

> 完整五档表（5~9 层大型/巨型 1 个、10~14 层全部 1 个、15~19 层大型/巨型 2 个、20 层+ 全部 2 个）为后续目标，当前 Demo（5 层）只实现第 5 层这一档。

变位槽作为功能槽的附加层，不单独占用槽位计数。空变位槽不产生修饰效果。各放置槽（含变位槽）抽取刻印权重按玩家在该槽（槽位+位格）造成击杀的记录提升（详见 2.4.3）。Boss 刻印等级 = `clamp(1 + 层数 / 2, 1, 3)`（1~5 层为 1 / 2 / 2 / 3 / 3）；每个槽位刻印按当前层 Tier 滚 1 条词条。

**时机驱动的分层 AI 决策**：刻印怪 AI 采用固定骨架 + 时机驱动的标签查询，不采用权重混算。仅本位标签参与行为决策，变位标签被忽略。决策分为三层，按执行时机分层查询（完整实现见 4.2）：

- **位移决策**（刚被赋予 / 受到威胁时触发）：读取位移槽刻印的本位标签，Dash 向玩家方向突进，Escape 远离玩家（向后/侧向位移），无标签/空槽不主动使用位移。另有触发扩展：Dash 时玩家过远（≥ `RangedMax × 1.3`）、Escape 时玩家贴脸（≤ 200）。
- **技能决策**（技能槽冷却完毕时触发）：读取技能槽刻印的本位标签，Ranged 保持 600~1000 距离释放，Melee 移动到近战范围（<200）释放，AOE 移动到近战范围（≤260）释放，Heal 生命 <50% 时释放，Summon 在 1000 距离内释放，无标签默认近战范围释放。
- **普攻决策**（技能槽冷却中时触发）：读取普攻槽刻印的本位标签，Ranged 保持 600~1000 距离循环普攻，Melee 近战范围循环普攻，无标签/空槽 → 默认近战挥击。

**行为标签定义**：

| 标签 | 含义 | 影响阈值 | 适用槽位 |
|---|---|---|---|
| Melee | 近战攻击 | 距离 <200 | 普攻/技能 |
| Ranged | 远程攻击 | 保持 600~1000 | 普攻/技能 |
| AOE | 范围技能 | 移动到近战范围释放 | 技能 |
| Dash | 突进 | 向玩家突进 / 过远时拉近 | 位移 |
| Escape | 躲避 | 远离玩家 / 贴脸时使用 | 位移 |
| Heal | 治疗 | 生命 <50% 时释放 | 技能 |
| Summon | 召唤 | 在玩家方向中距离释放 | 技能 |

设计原则：行为可预期。玩家通过 UI 看到敌人携带的刻印标签，即可预判其行动模式，形成"观察、对策、执行"的策略循环。变位标签不参与决策，保证行为逻辑纯净。

标签口径：元素保留 `Wind` / `Soil`（与代码、标签一致）；行为标签以上述七类为准（`Tags.AI.Melee / Ranged / AOE / Dash / Escape / Heal / Summon`）。旧 `Tags.AI.Range` 读取处按 `Ranged` 兼容处理。

#### 2.4.3. 信息素机制

小怪波中击杀小怪时，信息素记录**造成击杀的伤害元素属性**与**造成击杀的攻击的刻印、槽位、位格**：每次击杀记一条（元素 Fire / Water / Wind / Soil 累计 + 刻印 ID + 放置槽，如「火、连烽、普攻、变位」）。`None` 不计入。信息素账户由 `AC_GameState` 持有（`FPheromoneData`），`AC_Pheromone` 已删除；相关表现由 HUD 承担。Boss 击杀不计入信息素。

- 只有 `MobWave` 阶段的击杀计入；进入 `LayerStart` 时清空残留（跨层从零开始）。
- 击杀归因来源：死亡结算时取伤害 GE 的 `SourceObject` 刻印（融合内源记录自身 ID）；元素优先取伤害 spec 的元素动态标签（变位转属性也会正确记录），否则回退来源刻印 `GlyphAttribute`；放置槽取 `SourceGlyph->GlyphType`。
- 数据：`FPheromoneData` 含 `Amounts / TotalAmount / KillRecords`；`AddKill(Attribute, GlyphID, SlotType, Amount, KillCount)` 同时累计元素与记录；`GetKillCount(SlotType, GlyphID)`、`GetSlotKillTotal(SlotType)` 供 Boss 生成使用。

Boss 波开始时吸收本层全部信息素并归零，作为生成刻印怪的喂养材料；生成 Boss 时：
- 四元素抗性按被吸收信息素的元素占比决定（见 2.4.4）；
- 每个放置槽（含第 5 层的普攻变位槽）抽取刻印时，**按玩家在该槽（槽位+位格）用某刻印造成击杀的次数加权**：
  `SlotWeight = BaseWeight × (1 + BossSlotKillWeightPerKill × 该槽该刻印击杀次数)`，`BossSlotKillWeightPerKill = 0.5`（可调）；
  `BaseWeight` = 权重池原权重（12 枚各 1）×（该刻印元素在本层信息素中 >0 时 ×3）。
  例如玩家在普攻变位用连烽击杀 3 次 → Boss 抽普攻变位时连烽权重 3 × (1 + 0.5×3) = 7.5。同池无放回。

关键链路：击杀记录（元素 + 刻印 + 槽位 + 位格）→ 刻印怪同元素权重 ×3、各放置槽按击杀记录加权、抗性按元素占比 → 刻印怪携带玩家用过的刻印与对应槽位 → 分层 AI 读取标签 → 行为自动适配标签语义。

玩家喂什么，就打什么，这套机制迫使玩家在不同套路之间切换。

#### 2.4.4. 抗性机制

刻印怪抗性按被吸收信息素中该伤害类型的占比决定，占比越高抗性越高。当前公式：

`该元素抗性 = 该元素信息素量 / 本层信息素总量 × 60%`（总量为 0 时抗性为 0），抗性上限 60%，数值可调。

刻印怪生成时把四种元素抗性写入 `UC_AttributeSet`（0~1 钳制），伤害管线按抗性结算；伤害 spec 含 `CTags.Datas.IgnoreResistance` 时跳过抗性（间隙变位）。

外观以发光颜色体现信息素与抗性（主导元素色写入 Boss 染色）。跨层不额外重置：Boss 吸收后本层账户归零，下一层从零累积。

### 2.5. 基础战斗属性

- 生命值 100（玩家 / 小怪 / Boss 基础值，`GE_Init`）
- 玩家移动速度 520（`AC_PlayerCharacter::BaseMoveSpeed`，BeginPlay 覆盖 `BaseWalkSpeed`）；小怪 560 / 400 / 600 / 700；Boss 600 / 560 / 530 / 500（小 / 中 / 大 / 巨）
- Shift 冲刺：移速 ×1.35（=702）；体力上限 100、消耗 22/s、停止 0.8s 后回复 16/s、耗尽后回到 ≥20 才能再次冲刺；仅在移动时生效；与轻风等移速修饰乘算；不另建输入资产（轮询 Shift 键）
- 近战攻击吸血：玩家方近战攻击（执行配置的 `BaseTags` 含 `Tags.AI.Melee`）按对伤害目标实际造成的生命损失回复 15% 生命（多目标分别结算；仅玩家方生效；Boss 不触发）
- 库容固定 8 格
- 词条数值随层数成长（Tier 按层，见 2.3.5）
- 掉落 / 顿悟 / 信息素：小怪刻印掉落 40%；小怪顿悟 5%，Boss 必顿悟；小怪击杀记信息素 +1（`PheromonePerKill`）
- 灵感值已废弃：顿悟改为概率/必触发，不保留内部计数与 UI

### 2.6. 视角与操作

- **小怪波**：俯视角，普攻 / 技能 / 位移均手动（按下沿触发，按住不自动连发）。
- **Boss 波**：第三人称越肩，三槽全手动。
- **转场**：0.5s 相机插值 + 界面/输入模式切换，可跳过（不影响 Boss 3s 生成延迟）。
- **位移槽**决定基础移动方式。
- **Q**：瞬切（当前配置 ↔ 预设，单套预设，5s 冷却）；**Shift**：冲刺。
- **Tab**：打开 / 关闭刻印库面板（半透明侧边栏，可见战场、可移动、不可攻击；打开时装配倒计时暂停）。
- 调整与瞬切不暂停游戏，全程风险自负。

### 2.7. 玩家体验节奏

- **轮回 1~2**：理解位置决定效果的语法，三槽八格等级 1~2，小怪波割草与爆装建立爽感。
- **轮回 3~5**：验证套路构建，感受信息素喂养与 Boss 波对抗，等级 3、顿悟、融合、残响图鉴全面展开。
- **轮回 6 及以上**：融合构筑深度，应对动态变化的刻印怪。后续扩展规划包括体系选择、第四槽、宝物及进阶刻印等。

### 2.8. 流程控制

阶段枚举 `EGamePhase`：`None`、`LayerStart`、`MobWave`、`BossTransition`、`BossWave`、`Epiphany`、`Fall`、`PlayerDeath`、`Victory`、`StartScreen`、`Equip`（后两个追加在末尾，不改已有枚举值）。

```
启动 → StartScreen（开始界面：全屏遮罩 + 暂停 + 隐藏 HUD；?StartLoop=1 绕过）
         ├─ 进入循环 → StartFlow → LayerStart(第 1 层)
         │        → 初始池选择弹窗 → 确认（发所选 1 枚）→ Equip（5s 装配倒计时）→ MobWave
         ├─ 残响图鉴 → 图鉴面板（关闭后回到开始界面）
         └─ 退出游戏 → 保存元进度 → QuitGame

每层：LayerStart (1s) → MobWave → 清空 → BossTransition (0.5s，可跳过)
      → BossWave（3s 延迟）→ 生成 Boss → 击破 → Epiphany → Fall (0.5s)
第 5 层通过 → Victory；任意阶段死亡 → PlayerDeath

结算界面（死亡/通关共用）
   ├─ 回到开始界面 → 重载当前关卡 → StartScreen
   └─ 再来一局   → 重载当前关卡（StartLoop=1）→ 直接进入循环
```

- **开始界面** `UC_StartScreenWidget`：标题 + 元进度摘要（总残响、初始池解锁数、层数）+ 按钮「进入循环 / 残响图鉴 / 退出游戏」；`bEnableStartScreen = true` 且无 `?StartLoop=1` 时进入。
- **初始池 → 装配**：第 1 层 `LayerStart` 等初始池选择完成（`OnInitialPoolResolved`）→ `Equip`（`InitialEquipDuration = 5s`）；打开刻印库面板（或游戏暂停）时不扣时间；到 0 → `MobWave`；HUD 显示「装配刻印：X.Xs」。若初始池在进入循环前已由调试命令完成，则走旧路径 `LayerStart → 1s → MobWave`。后续层仍 `LayerStart 1s → MobWave`。
- **Boss 生成延迟**：进入 `BossWave` 先吸收信息素，`BossSpawnDelay = 3s` 后生成 Boss；HUD 显示「Boss 即将出现：X.Xs」；跳过转场不跳过 3s。
- **顿悟**：`Epiphany` 阶段弹出顿悟界面（融合 / 升级 / 跳过）；层末顿悟完成 → `Fall` → 下一层 `LayerStart`；小怪波中触发 → 完成后恢复当前波次。
- **结算界面** `UC_RunResultWidget`（死亡 / 通关共用）：标题「轮回终结」/「轮回完成」；抵达层数；「残响收获」逐枚明细（`GlyphID ×N`）、本轮回响 +N · 当前总残响、本轮新解锁初始池；按钮「回到开始界面」`ReturnToStartScreen` / 「再来一局」`RequestRestart`（重载并带 `StartLoop=1`）。
- **结算数据** `FRunResultSummary`：`StartFlow` 时对元存档做快照（`RunBaselineResonance` / `RunBaselineUnlockedPool`）；进入 `PlayerDeath` / `Victory` 时先做库存转残响，再生成汇总（`bVictory`、`LayerReached`、`LayerCount`、`TotalResonanceGained`、`ResonanceGains`、`NewlyUnlockedPoolIDs`、`TotalResonanceAfter`）。
- **输入 / 暂停**：`PlayerController::IsGameplayInputBlocked` 在 `StartScreen` / `PlayerDeath` / `Victory` 屏蔽移动、视角、三槽与菜单键；`UIComponent::IsAnyModalOpen` 统一模态（开始 / 结算 / 图鉴 / 初始池 / 获取弹窗 / 顿悟）的输入模式与光标；开始 / 结算期间折叠战斗 HUD。
- **配置字段**（`EditDefaultsOnly`，BP 可覆盖）：`bEnableStartScreen = true`、`InitialEquipDuration = 5.0`、`BossSpawnDelay = 3.0`、`LayerStartDelay = 1.0`、`BossTransitionDuration = 0.5`、`FallDuration = 0.5`、`EpiphanyPlaceholderDuration = 0.5`。

### 2.9. 关卡配置与数值平衡

五层配置由 C++ 默认表 `Map/C_LayerBalance.h/.cpp`（`namespace GlyphBalance`）提供；`AC_GameMode` 构造与 `BeginPlay` 通过 `ApplyCppDefaultConfig()` 覆盖 BP 里保存的旧 `LayerConfigs / GlyphWeightPool / InitialPoolEntries / BossClass / MobGlyphDropChance`（`bUseCppLayerConfig = true`，可设 false 退回 BP 手调）。

**五层配置表（`GlyphBalance::BuildDefaultLayers`）**

| 层 | 小怪数 | 配比 近战/远程/冲锋/自爆 | 每只 HP（倍率） | 小怪波总 HP | BossHealthScale | 体型权重 小/中/大/巨 | Boss HP 小/中/大/巨 | 变位槽 | 异象 |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 5 | 60 / 40 / – / – | 20（×0.20） | 100 | 1.00 | 0.7 / 0.3 / 0 / 0 | 100 / 160 / – / – | 否 | 无 |
| 2 | 6 | 40 / 35 / 25 / – | 30（×0.30） | 180 | 1.25 | 0.4 / 0.5 / 0.1 / 0 | 125 / 200 / 350 / – | 否 | 无 |
| 3 | 7 | 30 / 30 / 20 / 20 | 50（×0.50） | 350 | 1.55 | 0.2 / 0.5 / 0.3 / 0 | 155 / 248 / 434 / – | 否 | 无 |
| 4 | 8 | 25 / 30 / 25 / 20 | 70（×0.70） | 560 | 1.85 | 0.1 / 0.4 / 0.4 / 0.1 | 185 / 296 / 518 / 832 | 否 | 无 |
| 5 | 9 | 25 / 25 / 25 / 25 | 90（×0.90） | 810 | 2.20 | 0 / 0.2 / 0.5 / 0.3 | – / 352 / 616 / 990 | **是** | **Dusk** |

- 基础生命 100；Boss 实际 HP = 100 × `BossHealthScale` × 体型倍率（小 1.0 / 中 1.6 / 大 2.8 / 巨 4.5）。
- 小怪逐层变肉（2 → 9 刀，按 10 伤害普攻估算），伤害不变；压力靠数量（5→9）与类型引入（L1 近战/远程 → L2 加冲锋 → L3 起加自爆）。
- 小怪波总 HP 100 → 180 → 350 → 560 → 810；期望 Boss HP 118 → 185 → 285 → 427 → 675；整局目标约 3.5~4.5 分钟（12-24 首次 PIE 通关实测 6 分 03 秒，之后做了起手 1 枚 + 掉落 40% 调整，未再测）。
- Boss 刻印等级按层 1 / 2 / 2 / 3 / 3；Boss 刻印冷却 ×1.5~2.0（最低 3s）。

**环境覆盖（5 层全部覆盖灯光与雾）**

| 层 | 灯光颜色 | 强度 | 雾颜色 | 雾密度 |
|---|---|---|---|---|
| 1 | (1.00, 0.95, 0.85) | 4.0 | (0.55, 0.60, 0.70) | 0.015 |
| 2 | (1.00, 0.90, 0.75) | 3.5 | (0.60, 0.55, 0.45) | 0.020 |
| 3 | (0.75, 0.85, 1.00) | 3.0 | (0.35, 0.40, 0.50) | 0.030 |
| 4 | (0.60, 0.60, 0.75) | 2.0 | (0.20, 0.20, 0.28) | 0.050 |
| 5 | (1.00, 0.55, 0.45) | 3.0 | (0.35, 0.15, 0.15) | 0.040 |

**规则数值一览**

| 规则 | 值 | 位置 |
|---|---|---|
| 刻印掉落概率 | 40%（`MobGlyphDropChance`） | `GlyphBalance` / `AC_GameMode` |
| 小怪顿悟概率 | 5%（`MobEpiphanyChance`） | `AC_GameMode` |
| Boss 顿悟 | 100% | `AC_GameMode` |
| 每杀信息素 | 1（`PheromonePerKill`，仅 MobWave） | `AC_GameMode` |
| 同元素抽取权重 | ×3（`BossSameElementWeightMultiplier`） | `AC_GameMode` |
| 各槽击杀加权 | 每杀 +50%（`BossSlotKillWeightPerKill = 0.5`） | `AC_GameMode` |
| 抗性 | 元素量 / 总量 × 0.6，上限 0.6 | `AC_GameMode::ApplyBossResistances` |
| 初始池解锁 | 默认 4 枚；其余 8 枚需自身残响 ≥5 | `GlyphBalance` |
| 刻印权重池 | 12 枚 C++ 刻印各权重 1 | `GlyphBalance::BuildDefaultGlyphWeightPool` |
| 瞬切冷却 | 5s | `UC_GlyphInventoryComponent::PresetCooldownSeconds` |

---

## 3. 刻印系统设计

### 3.1. 刻印结构

每枚刻印是继承 `UC_GlyphBase`（UObject 子类）的 C++ 类，12 枚内置类位于 `Glyph/Glyphs/C_Glyph_<Name>.h/.cpp`。刻印本身无物理实体，不继承 AActor；所有刻印实例由 `UC_GlyphInventoryComponent` 持有和管理（`NewObject<UC_GlyphBase>()`）。

基础信息：唯一标识符 `GlyphID`、显示名（内置中文名表 + 融合拼接 `GetDisplayName()`）、元素属性 `GlyphAttribute`、等级上限 / 当前等级（`MaxLevel = 3`、`CurrentLevel`）、词条数组 `Affixes`、当前放置类型 `GlyphType`（AttackBase / AttackVariant / SkillBase / SkillVariant / MoveBase / MoveVariant）。

**三级配置表**：`LevelConfigurations`（`TArray<FGlyphLevelConfig>`，索引 0/1/2 = L1/L2/L3），每级含：

- 三套 `FGlyphConfigurationContext`：`Attack / Skill / Move`；
- 三条数据化时间轴 `AttackTimeline / SkillTimeline / MoveTimeline`（`FGlyphTimeline`）；
- 三组连段窗口 `AttackComboWindows / SkillComboWindows / MoveComboWindows`。

12 枚 C++ 刻印在构造函数中写死分级数据（数值仍为 `EditDefaultsOnly` 字段，BP 子类可覆盖）；刻印独有数值放各自 `LevelParams` 结构体数组。L1 配置镜像到 `AttackConfiguration / SkillConfiguration / MoveConfiguration`（HUD / Boss AI / 融合读取 `BaseTags` 与变位展示）。`RunningConfiguration` 是装配后的运行时副本（见 3.8 / 6.4.3）。

**执行入口**：`ActivateGlyph()`（虚函数）→ 按 `GlyphType` + `CurrentLevel` 取对应时间轴 `StartTimeline`；时间轴事件由 `HandleTimelineEvent(Event)`（纯 C++ 虚函数，子类重写）派发。执行期间由 `OwningAbility`（弱引用）关联功能槽 Ability；`EndAction / EndActionAfter / InterruptExecution` 结束，`CleanupExecution`（由库存 `NotifyAbilityEnded` 触发）统一清理时间轴、计时器、输入窗口、受击回调、位移与临时表现。

**冷却**：`ApplyCooldown(BaseGlyphType)`（BlueprintNativeEvent，C++ 默认实现）按槽取冷却 GE（`GE_AttackCD / GE_SkillCD / GE_MoveCD`），以 `CTags.Datas.Duration` 写入 `RunningConfiguration.Cooldown`；冷却 ≤ 0 不施加。

**变位接入**：`PreProcessContext`（修改运行配置）、`PreActivate`（激活前准备）、`BaseEventReceived`（事件增量）、`ApplySlotEffect / RemoveSlotEffect`（槽位常驻被动）。变位刻印的 `GlyphType`（AttackVariant / SkillVariant / MoveVariant）表示其所在功能槽。本位不持有变位引用，也不为变位预留逻辑分支。

**执行令牌**：每次激活 / 清理自增 `ExecutionToken`；计时器回调、时间轴、输入窗口、受击回调仅在令牌一致且 `IsExecutionValid()`（`OwningAbility` 有效且 active）时生效，避免同槽重入 / 快速连按触发过期回调。

**受击中断**：`bInterruptOnDamaged`（`EditDefaultsOnly`，默认 false；12 枚均不启用——岩片盾反 / 格挡依赖"受击且免伤"判定）；受击且非免伤时中断当前执行。

**槽位效果**：`ApplySlotEffect / RemoveSlotEffect`（虚函数）由库存 `BindGlyph / UnbindGlyph` 在刻印装入 / 移出放置槽时统一调用（本位刻印收到本位槽类型，变位来源收到对应变位槽类型；`UpgradeGlyph`、`SetGlyphType`、`UnequipSlot`、融合、预设应用、测试关卡直放均经由此路径自动刷新）。

### 3.2. 蓄力系统

蓄力作为刻印的可选行为，由 `UC_GlyphInventoryComponent` 统一调度，与 GAS 的 AbilityTask 解耦。刻印的 `FGlyphConfigurationContext` 中包含 `TArray<FGlyphChargeContext> ChargeContexts`，每段包含蓄力时间与七项倍率：

- `ChargeTime`：该段蓄力时间；
- `DamageRate`（作用于 `Damage`）、`CollisionSizeRate`（作用于 `CollisionSize.X`）、`SpawnActorDamageRate`（作用于 `SpawnActorContext.Damage`）、`SpawnActorSizeRate`、`SpawnActorSpeedRate`、`SpawnActorRangeRate`；
- `KnockbackDistance`：该段**蓄满**时叠加到 `SpawnActorContext.KnockbackDistance`（部分蓄力不叠加）。

流程：`ActivateSlotGlyph` 发现 `ChargeContexts` 非空时进入蓄力（`ChargeContexts` 为空则直接 `ActivateGlyph`）；`TickComponent` 以绝对时间差逐段推进 `ChargeIndex`（按槽独立）；松开（`HandleSlotInputReleased`）或蓄满 → `FinishChargeForSlot`：按实际蓄力时长调用 `SettleGlyphCharge(Context, ChargeTime)`（部分段线性、满段叠加击退）→ 钳制 → 写 `RunningConfiguration` → `ActivateGlyph`。

- 蓄力动画不通过 `AbilityTask_PlayMontageAndWait` 播放（避免打包后首次播放的异步时序问题，详见 9.3.2）；当前无蒙太奇/动画资源，蓄力表现由灰盒 Halo 驱动（`UC_GreyVfxComponent` 读取 `IsCharging() / GetChargeProgress01()`，颜色取正在蓄力刻印的元素色）。
- Ability 结束 / 取消时蓄力中断，不执行激活；蓄力完成时仅在 `OwningAbility` 仍有效时调用 `ActivateGlyph`。
- 使用蓄力的刻印：沉砾普攻（1.0s 蓄满：伤害 ×1.5、速度 ×1.5、射程 ×3，瞬发 4m → 12m）；露珠变位（为本位追加蓄力段，1.0s/段：L1 1 段 +50%；L2 1 段 +60% 且范围 ×1.25；L3 2 段 1.25 × 1.4 + 击退 3m）。

### 3.3. 事件系统

事件类型共有五种：Cast（技能释放）、Spawn（生成实体）、Travel（持续过程）、Hit（命中目标）、Finish（技能结束）。事件上下文 `FGlyphEventContext` 为只读通知数据，包含：

- `BaseGlyph`：本位刻印引用；
- `EventLocation`：事件位置；
- `EventToward`：事件方向；
- `HitActor`：命中目标；
- `EventMagnitude`：本次命中伤害量（OnHit 时填充；回音变位等按"本次伤害 × 比例"用）。

事件不承载"可修改伤害/扩展参数"的职责；变位需要修改数值时，在激活前通过 `PreProcessContext` 修改运行配置，而不是在事件响应中修改 Context。

事件流：功能槽 Ability 激活后调用 `UC_GlyphInventoryComponent::ActivateSlotGlyph(SlotType, AbilityRef)`。InventoryComponent 按槽位解析路由（本位 / 变位来源，见 2.3.4），逐个调用变位 `PreProcessContext` 得到 `RunningConfiguration`，再调用本位的 `PreActivate` / `ActivateGlyph`。本位在执行过程中通过 `BaseEvent(EventType, Context)` 广播事件（`BroadcastCastEvent` 负责填位置/朝向并广播 OnCast）；变位在 `BaseEventReceived` 中接收，按事件类型与自身 `GlyphType` 执行增量逻辑。

`OnTravel` 的持续广播由刻印自身 / 生成物驱动：位移期间 `MoveOwner` 按距离间隔（1m）广播；投射物沿途每 1m 广播。

### 3.4. 数据化时间轴与连段

**数据化时间轴**：C++ 刻印每槽逻辑 = 时间轴（时刻 + 事件名）+ `HandleTimelineEvent`（做什么）。动画 / 蒙太奇只作表现，不驱动逻辑。

- 结构：`FGlyphTimelineEvent{ Time, EventName, Interval, Count }`、`FGlyphTimeline{ Duration, Events }`；存于 `FGlyphLevelConfig` 的三条时间轴（三级 × 三槽各自独立）。
- 启动：`ActivateGlyph` 取本级对应槽时间轴（非空）→ `StartTimeline`；`Duration` 到时自动 `EndAction()`；`Time <= 0` 的事件在 `StartTimeline` 内同步触发；`Interval > 0` 的事件按 `Interval × Count` 周期触发（引导 / 连射）；`Time` 等于 `Duration` 的事件先于自动结束触发。
- 计时：`FTimerManager` 世界计时器（跟随暂停与时间膨胀）。
- 事件名由刻印自定（如 `Hit / Stage / Spawn / LoopTick / Throw / Field / Leap / Blink / Burrow / Emerge / Counter / Block / Guard / Bash / Breath / Mist / Ghost / Wave / Blast / Backfly / Flip / Fire / Shot / Roll / Thrust / Strike / LaserTick / Overload / Heal / Cleanse / Stealth / Spawn` 等，逐枚见各刻印 cpp）。
- 表现钩子：`OnTimelineNotify(EventName)`（BlueprintNativeEvent，默认路由 `GreyVfx::HandleGlyphVisualEvent`，`StartTimeline` 自动发 `Begin`、清理时发 `End`）；`OnDamageDealtNotify(Target, HitLocation, Damage)`（默认播 HitSpark）。BP 子类可覆盖。
- 清理：`StopTimeline()` 提前停止；执行结束 / 打断统一清理后续事件与自动结束。

**连段（Combo）**：可连续释放的技能用连段窗口数组驱动——窗口内再次输入释放下一段；窗口过期（或最后一段释放、执行被打断）才进入冷却。

- 数据：`FGlyphLevelConfig` 的 `AttackComboWindows / SkillComboWindows / MoveComboWindows`（索引 i = 第 i+1 段就绪后可再次输入释放第 i+2 段的窗口时长；空数组 = 非连段，激活即冷却）。
- 激活：数组非空 → `ActivateGlyph` 不立即冷却（`bCooldownPending = true`，段序号 0），照常执行第 1 段。
- `OpenComboWindow(CompletedStageIndex)`：第 1 段就绪时由刻印逻辑调用，开该槽输入窗口 + 到期定时器；窗口内再次按该槽 → 段号 +1 → `ExecuteComboStage(StageIndex)`（子类重写）→ 若还有下一窗口则自动开窗，否则连段结束立即 `ApplyCooldown`。
- 窗口过期未输入 → `FinishCombo()` → 关窗 → `ApplyCooldown` → `EndAction()`；清理时若 `bCooldownPending` 未结算 → 立即补冷却（防打断白嫖冷却）。
- 用例：露珠 L3 技能（`SkillComboWindows = {6}`：环绕期间再次施放任一槽合体巨型水球）；间隙技能（`{0.9, 0.9}`：3 段突刺）。

### 3.5. 输入管线

- **按键边沿**：`AC_PlayerController` 三槽改绑 `Started`（按下沿）→ `GIC->HandleSlotInputPressed(SlotType)`，返回 false 才激活功能槽 Ability；`Completed`（松开沿）→ `GIC->HandleSlotInputReleased(SlotType)`。**按住不自动连发**。
- **每槽输入状态**（`FGlyphSlotRuntimeState`）：是否按住、按下时刻（按住时长）、当前执行刻印 / Ability、蓄力状态、输入窗口。
- **按下处理 `HandleSlotInputPressed`**：① 该槽有未过期输入窗口 → 消费本次按下并回调（参数 `StageIndex`），回调内可再开窗（多段）；② 该槽有执行中刻印 → 调 `OnSlotInputPressed(SlotType)` 并返回 true；③ 否则返回 false → Controller 激活 Ability。
- **松开处理 `HandleSlotInputReleased`**：① 该槽正在蓄力 → 结算并激活；② 否则该槽有执行中刻印 → `OnSlotInputReleased(SlotType)`；③ 其余空操作。
- 刻印查询：`IsSlotInputHeld(SlotType)`、`GetSlotHeldDuration(SlotType)`。
- **输入窗口**：`OpenInputWindow(SlotType, Duration, OnTriggered)` / `CloseInputWindow`；每槽至多一个窗口；记录开窗刻印，随其执行结束 / 被打断自动关闭；过期在按下时懒判定（不占计时器）。
- 用例：岩片普攻按住持盾、松开盾击（`OnSlotInputReleased`）；潮雾 / 沉砾"再按该位移键提前结束"；间隙 L3 每段后 0.4s 强普窗口（按普攻键）；连段（见 3.4）。
- AI 直接 `TryActivateAbilitiesByTag`，不走 Controller，没有按下 / 松开边、不消费输入窗口（窗口自然过期）；岩片类"持满 2s 超时"兜底。

### 3.6. 伤害、状态与受击管线

**三方职责边界**：

| 归属 | 负责 | 不负责 |
|---|---|---|
| **状态层**（`AC_BaseCharacter`，不新建组件） | 带数值 / 载荷 / 时长的全部临时状态（`Slow / Root / Wet / Blinded / Taunted / Invisible / DamageImmune / DebuffImmune / Guard`）；护盾池；移速结算（含移速倍率修饰与常驻减伤修饰）；阵营判断；受击回调 | 持久属性数值；伤害结算；能力 / 事件 / 冷却 / 元素标签 |
| **AttributeSet**（GAS 属性） | `Health / MaxHealth / IncomingDamage / 四元素抗性`；`PostGameplayEffectExecute(IncomingDamage)` 是伤害结算唯一入口 | 不保存临时状态、不判时长；只调用状态层接口 |
| **GAS tag / GE** | 伤害身份与数据：`CTags.Datas.Elements.*`（spec 动态标签）、`CTags.Datas.Damage / Duration`（SetByCaller）、`CTags.Datas.IgnoreResistance`；事件与冷却：`CTags.Events.Hit`、`CTags.Cooldowns.*`；能力 / AI：`BaseTags` / `Tags.AI.*`；周期型 DOT：GE（`GE_FireDOT` 等） | 不用裸 tag 表达带数值 / 时长的状态 |

**状态层接口**（`AC_BaseCharacter`）：`AddStatus / ClearStatus / HasStatus / GetStatusValue`；带载荷 setter `SetTaunt / SetInvisible(Duration, SourceLevel) / SetBlinded(Direction, Duration)` 与 `GetTaunter / GetInvisibleSourceLevel / GetBlindDirection`；`IsDamageImmune()`；`GetIncomingDamageMultiplier()`（= (1 + 易伤) × (1 − 减伤)，钳到 ≥0）；`NotifyDamageReceived(RawDamage, FinalDamage)`（受击解隐 + 受击回调 + 受击中断判定）；`BindOwnerDamaged / UnbindOwnerDamaged`；护盾池 `AddShield(Amount, Duration, Cap)` / `AbsorbByShield`；移速修饰 `AddMoveSpeedModifier(Source, Rate, Duration)` / `RemoveMoveSpeedModifiers(Source)`；常驻减伤 `AddDamageReductionModifier / RemoveDamageReductionModifiers`（与 Guard 相加后钳到 1）；击退 `ApplyKnockbackMotion / ApplyPullStepMotion`；阵营 `TeamId`（玩家与玩家侧召唤 = 0，敌人 = 1）、`IsHostileTo`。

**`IncomingDamage` 结算顺序**（`UC_AttributeSet::PostGameplayEffectExecute`）：

1. 抗性计算（元素动态标签 → 对应抗性）；spec 含 `CTags.Datas.IgnoreResistance` 时跳过抗性；
2. 状态层 `IsDamageImmune()` → 0；否则乘 `GetIncomingDamageMultiplier()`（易伤 × 减伤）；
3. 护盾先吃伤害（`AbsorbByShield`）；
4. `NotifyDamageReceived(RawDamage, FinalDamage)`：盾反 / 格挡成功判定、受击解除隐身、受击中断判定；
5. 扣 `Health`（钳制 0~MaxHealth）、生命由正归零时触发死亡并组装击杀归因 `FGlyphKillSource`（`GlyphClass / GlyphID / Attribute / PlacementSlot`）。

**隐身**：受击 → `NotifyDamageReceived` 内清除 `Invisible`；攻击 → `ApplyDamageToTarget` 成功后按"隐身来源刻印等级 ≥3"对本次伤害 ×1.5（突袭），随后清除隐身。

**治疗 / 净化**：`HealTarget` 直接改 Health（返回实际治疗量，调用方决定溢出是否转护盾）；`CleanseDebuffs` 清状态层 debuff 并移除带 `Tags.States.DOT.*` 的 GE；`DebuffImmune` 期间新减益（减速 / 禁锢 / 潮湿 / 失明 / 嘲讽 / DOT）被拒绝。

**近战吸血 15%**：`UC_GlyphBase::IsMeleeExecution()` 判定当前执行配置 `RunningConfiguration.BaseTags` 含 `Tags.AI.Melee`；`ApplyDamageToTarget` 在伤害 GE 结算前后读取目标生命差（实际伤害），玩家方（`IsPlayerControlled()`）按 `实际伤害 × MeleeLifestealRatio(0.15)` 回复施法者生命（`HealTarget`）；多目标分别结算；AOE / 多段 / 本次执行的变位附加伤害同样按实际掉血结算；Boss 方不触发。

**伤害工具**：`ApplyDamageToTarget`（即时伤害统一入口：校验目标 → 构建 `FGameplayEffectContextHandle` 并 `AddSourceObject` 附加当前刻印 → `SetByCaller` 写 Damage、元素转动态标签 `CTags.Datas.Elements.*`（`DamageAttribute` 为 None 时回退刻印 `GlyphAttribute`）、按 `RunningConfiguration.IgnoreResistanceChance` 掷骰加 `CTags.Datas.IgnoreResistance` → 应用伤害 GE → 发 `CTags.Events.Hit` 并广播本位 `OnHit`；目标为 `AC_GlyphDust` 时走粉尘分支：火属性 → 引爆，非火无操作，不进入 GE / `OnHit` 路径；含隐身突袭 ×1.5 与近战吸血）、`ApplyDamageToTargets`、`ApplyAreaDamage`。

### 3.7. 生成物与位移

**生成物 C++ 类**（`Glyph/Actors/`，基类 `AC_GlyphSpawnActor`：`Glyph` 弱引用 / `Damage` / `DamageAttribute`）：

| 类 | 职责 |
|---|---|
| `AC_GlyphProjectile` | 投射物：直线 / 追踪 / 回旋 / 环绕；穿透次数、同目标再命中间隔、`bIgnoreObstacle`、命中回调、击退、命中 / 过期回调；判定形状 Sphere / Cross；默认为灰盒外观（可由 `ProjectileClass` 覆盖） |
| `AC_GlyphField` | 区域场 / 残留场：球形或线段（沿路径）；周期 tick：伤害、减速、禁锢、潮湿、失明、牵引；结束时可爆散 / 击飞 |
| `AC_GlyphDust` | 粉尘（燃屑）：半径 1m 球形判定、持续 3s；自然消失小爆炸 2 点；火属性攻击命中（近战球/盒/线、锥形、投射物、场 tick、范围伤害）→ 大爆炸 5 点并击退；爆炸为火属性范围伤害、按球相交自然连锁；`bTriggered` 防重入；引爆不算投射物命中（不触发 OnHit、不扣穿透、不销毁） |
| `AC_GlyphSummonActor` | 召唤物（陶俑）：继承 `AC_BaseCharacter`、自带 ASC / AttributeSet（可受击、有生命）；模式 Charge（冲撞）/ Turret（投石）/ Taunt（嘲讽）；被毁爆炸、首次撞击分裂、头顶血条 |

生成入口（`UC_GlyphBase`）：`SpawnProjectile(FGlyphProjectileParams)`、`FireProjectileVolley(BaseParams, Directions, PerShotInterval)`（多发 / 连射 / 扇形 / 双枪 / 上下 / 品字）、`SpawnField(FGlyphFieldParams)`、`SpawnDust(FGlyphDustParams)`、`SpawnSummon(FGlyphSummonParams)`；外观类由 `ProjectileClass / FieldClass / DustClass / SummonClass` 覆盖（留空用 C++ 基类默认灰盒外观）。

**位移**：`MoveOwner(const FGlyphMoveRequest&)`：`Direction / Distance / Duration / Mode(Sweep 带碰撞扫掠、Ghost 穿障碍与敌人、Blink 瞬移) / ArcHeight（Z 抛物线，腾跃）/ OnFinished`；位移期间始终按距离（1m）广播 `OnTravel`。`StopMove()` 提前结束；`TeleportOwner(Location)` 瞬移；`ApplyKnockback(Target, Direction, Distance, Duration, LaunchZ)` 击退 / 击飞；`ApplyPullStep(Target, Center, StrengthPerSecond, DeltaTime)` 牵引（场 tick 调用）。

### 3.8. 工具函数

`UC_GlyphBase` 直接提供全部工具函数（C++ 侧调用；部分 `BlueprintCallable`）。旧 BP 兼容层（`AttackBase/SkillBase/MoveBase`、旧 `SpawnActor`、`CreateWaitGameplayEventTask / CreatePlayMontageAndWaitTask`、`ApplyEffectToTarget`、旧非 Ex 碰撞检测）已在 2026-12-26 清理删除。

**执行 / 时间轴 / 输入**

| 函数 | 说明 |
|---|---|
| `GetAvatar()` / `GetOwnerCharacter()` / `GetOwnerLocation()` / `GetOwnerForward()` | 施法者与位置朝向（激活时缓存，生成物回调仍可用） |
| `IsExecutionValid()` | 执行令牌一致且 `OwningAbility` 有效且 active |
| `BroadcastCastEvent()` | 填位置 / 朝向并广播 OnCast |
| `StartTimeline(Timeline)` / `StopTimeline()` | 启动 / 提前停止数据化时间轴 |
| `virtual HandleTimelineEvent(Event)` | 时间轴事件处理（子类重写） |
| `OnTimelineNotify(EventName)` / `OnDamageDealtNotify(Target, HitLocation, Damage)` | 表现钩子（BlueprintNativeEvent，默认实现走 GreyVfx） |
| `EndAction()` / `EndActionAfter(Delay)` / `InterruptExecution()` | 结束 / 延迟结束 / 打断 |
| `ScheduleDelayed(Delay, Callback)` / `ScheduleRepeating(Interval, Duration, Callback, bImmediate)` | 执行范围内计时器（结束自动清理） |
| `OnSlotInputPressed(SlotType)` / `OnSlotInputReleased(SlotType)` / `OnExecutionEnded()` | 输入 / 清理钩子（子类重写） |
| `IsSlotInputHeld(SlotType)` / `GetSlotHeldDuration(SlotType)` | 按住状态 / 时长（库存输入状态） |
| `OpenInputWindow(SlotType, Duration, OnTriggered)` / `CloseInputWindow(SlotType)` | 输入窗口（每槽一个，随执行结束关闭） |
| `OpenComboWindow(CompletedStageIndex)` / `virtual ExecuteComboStage(StageIndex)` / `IsInCombo()` / `GetComboStageIndex()` | 连段 |
| `virtual ActivateGlyph()` / `ApplyCooldown(BaseGlyphType)` / `TryEndAbility()` | 激活 / 冷却 / 结束 Ability |
| `virtual PreProcessContext` / `PreActivate` / `BaseEventReceived` | 变位钩子 |
| `virtual ApplySlotEffect / RemoveSlotEffect(SlotType, OwnerCharacter)` | 槽位效果（库存 BindGlyph / UnbindGlyph 调用） |
| `BaseEvent(EventType, Context)` / `OnBaseEvent` | 广播 / 订阅本位事件 |

**检测与索敌**

| 函数 | 说明 |
|---|---|
| `IsHostileActor(Other)` | 阵营判断 |
| `FindHostilesInSphere(Center, Radius)` / `FindHostilesInCone(Origin, Forward, Range, AngleDeg)` | 球 / 锥范围敌人 |
| `FindNearestHostile(Origin, MaxRange, Exclude)` | 最近敌人（索敌 / 弹射 / 追踪 / 导弹） |
| `FindHostilesInRange(Origin, MaxRange)` | 范围内敌人列表（激光、投石） |
| `DistributeTargets(Candidates, Count)` | 先每目标 1 个，多余随机分配到已有目标并返回重复项（调用方按下标算衰减） |
| `SphereCollisionOverlapCheckEx / BoxCollisionOverlapCheckEx / LineCollisionHitCheckEx(Avatar, Size/Length, ForwardOffset, ElevationOffset, bDrawDebug, bHostileOnly, bIgnoreObstacle, bIncludeDust)` | 带阵营 / 穿透 / 粉尘开关的检测（`bIncludeDust`：火属性攻击附带粉尘球命中） |
| `HitCheckForwardBox(Config, bIncludeDust)` / `HitCheckRadialSphere(Config, bIncludeDust)` / `HitCheckForwardLine(Config, bIncludeDust)` | 配置驱动的判定（长度/半径 = `CollisionSize.X`，盒宽 Y、高 Z；偏移取配置字段） |

**伤害 / 治疗 / 状态**

| 函数 | 说明 |
|---|---|
| `ApplyDamageToTarget(Target, Damage, Attribute, DamageEffect, OptionalParticleSystem)` | 即时伤害入口（见 3.6） |
| `ApplyDamageToTargets(Targets, Damage, Attribute, DamageEffect)` | 群体伤害（逐个走 ApplyDamageToTarget） |
| `ApplyAreaDamage(Center, Radius, Damage, Attribute, DamageEffect)` | 圆心范围伤害（火属性同时把与范围球相交的粉尘纳入引爆） |
| `ApplyStackedEffect(Target, Effect, Stacks, Duration, Magnitude)` | 带层数 / 数值的 GE 应用（DOT 等） |
| `HealTarget(Target, Amount)` | 直接回复，返回实际治疗量 |
| `GrantShield(Target, Amount, Duration, Cap)` | 护盾池 |
| `ApplySlow / ApplyRoot / ApplyWet / ApplyBlind / ApplyInvisible / ApplyDamageImmune / ApplyGuard` | 施加状态（减速 / 禁锢 / 潮湿易伤 / 失明 / 隐身 / 免伤 / 减伤） |
| `CleanseDebuffs(Target, ImmunityDuration)` | 净化 + 免疫 debuff |
| `BindOwnerDamaged(Callback)` / `UnbindOwnerDamaged(Handle)` | 受击回调（自动随执行结束解绑） |

**生成物 / 位移**：见 3.7。

**公共 helper**

| 函数 | 说明 |
|---|---|
| `GetLevelParams<T>(TArray<T>)` | 当前等级对应分级参数（索引 = clamp(当前等级,1,3)-1） |
| `FillProjectileParams(Out, Origin, Direction)` | 从 `RunningConfiguration.SpawnActorContext` 填投射物公共参数 |
| `GetProjectileOrigin(ExtraForward = 50)` | 发射原点：施法者 + 前方（`HitBoxForwardOffset + ExtraForward`）+ 高度偏移 |
| `BuildFanDirections(Forward, Count, StepAngleDeg)` | 扇形方向 |
| `ElementToAttributeTag(Attribute)` | 元素枚举 → `CTags.Datas.Elements.*` |
| `GetDisplayName()` / `GetDisplayNameForID(ID)` | 中文显示名（12 枚内置名表；融合 = 主源+副源） |
| `ApplyAITags(AttackTags, SkillTags, MoveTags)` | 构造函数末尾写三档 AI 标签 |
| `IsMeleeExecution()` / `MeleeLifestealRatio` | 近战判定 / 吸血比例 |

### 3.9. 刻印制作流程

1. 新建继承 `UC_GlyphBase` 的 C++ 类（`Glyph/Glyphs/C_Glyph_<Name>.h/.cpp`）。
2. 构造函数写基础信息：`GlyphID`（稳定标识，发布后不改名）、`GlyphName`、`GlyphAttribute`、`MaxLevel = 3`；写 `LevelParams`（分级结构参数）与 `LevelConfigurations`（三级 × 三槽的 `FGlyphConfigurationContext`、时间轴、连段窗口）。数值字段保持 `EditDefaultsOnly`；L1 镜像到 `Attack/Skill/MoveConfiguration`；末尾 `ApplyAITags` 写三档标签。
3. 重写 `HandleTimelineEvent(Event)` 实现三槽与变位逻辑（事件名 + 行为）；按需重写 `ActivateGlyph / ExecuteComboStage / OnSlotInputPressed/Released / OnExecutionEnded` 等钩子。
4. 变位：重写 `PreProcessContext_Implementation`（修改运行配置）、`BaseEventReceived_Implementation`（事件增量）；常驻被动重写 `ApplySlotEffect / RemoveSlotEffect`。
5. 可选：创建蓝图子类覆盖表现（`OnTimelineNotify` 等）或默认值 / 时间轴时刻；不建 BP 子类也可运行（灰盒）。
6. 把类加入 `GlyphBalance::BuildDefaultGlyphWeightPool` / `BuildDefaultInitialPoolEntries`；`Glyph.Validate` + 自动化 + 测试关卡（TestRange）验证三槽 × 三级与变位。

---

## 4. AI 系统设计

> 当前 AI 全部在 C++ 实现：小怪为固定状态机，刻印怪为 C++ 七标签分层决策器（`bUseCppAI = true`，BeginPlay 停用旧 BP 行为树）。旧行为树 / 黑板资产已删除。

### 4.1. 小怪行为

小怪（`AC_SmallMobCharacter` 及 4 个 C++ 子类）使用轻量状态机：`Chase → Windup → 出手 / 冲锋 / 引信 → Recover / Stagger`，在 `Tick` 中驱动。

- **通用**：追击玩家 → 到攻击距离后进入前摇（红色预警）→ 出手 → 后摇；群体分离（避免叠在一起）；前摇期间可被击杀；被减速 / 禁锢时移速规则生效（禁锢定身）。
- **近战 Melee**：`MeleePounce` 跃起前扑（高 0.7m、0.35s、距离 ≤2.6m，期间身体被半径 0.75m 的橙色半透明球包裹，球碰玩家结算一次伤害），扑击期间关闭 CharacterMovement。
- **远程 Ranged**：维持 500~800 距离（过远靠近、过近后撤）→ 瞄准 0.4s → 发射投射物（`AC_SmallMobProjectile`，12m/s）。
- **冲锋 Charger**：7m 内锁定方向蓄力 0.6s（红色直线预警 + 橙色碰撞球）→ 直线冲锋 8m（16m/s，命中半径 1.2m，球体接触判定）→ 撞墙硬直 1.5s。
- **自爆 Bomber**：进入 1.5m 或被击杀 → 引信 0.5s（红色环）→ 2.5m 范围爆炸 10 点；被击杀时延迟死亡保留完整击杀归因（信息素正确计入）。
- 召唤物（玩家侧 `AC_BaseCharacter` 子类）可被小怪攻击（阵营过滤按 `IsHostileTo`）。
- 待后续：失明 / 嘲讽 / 隐身对敌人行为的影响未接入（见 9.5）。

### 4.2. 刻印怪七标签分层决策

`AC_GlyphMonsterCharacter::TickCppAI`（`bUseCppAI = true`，每 0.15s 决策一次；施法中站定不决策）：

1. **位移槽触发**（每局首次 / 受威胁（受击后 0.6s 内）/ Dash 且玩家过远（≥1000×1.3）/ Escape 且玩家贴脸（≤200））：冷却完毕且有 Dash/Escape 标签 → 准备使用位移槽。
2. **技能槽**（冷却完毕）：按本位标签算距离带——Heal 需生命 <50%（原地）；Ranged 600~1000；AOE 0~260（近战范围 +60）；Summon 0~1000；Melee / 无标签 0~200。
3. **普攻槽**（冷却完毕）：Ranged 600~1000，否则近战 0~200；无标签 / 空槽 → 默认近战挥击回退。
4. **走位意图**（刻印意图优先：技能 → 位移 → 普攻）：距离 > WantMax → 靠近；< WantMin → 后撤；带内 → 切向环绕（`StrafeInputScale = 0.7`，每 2~4s 换向）。
5. **避障**：每 0.2s 检查实际位移，有移动指令却移动 <25cm（0.2s 内）→ 被挡，沿切线绕行 0.5s（左右各做一条 2m 射线，选空侧）。
6. **出手优先级**（`AIThinkInterval = 0.15s`）：刻印技能 > 刻印位移 > 基础攻击·震地 > 刻印普攻 > 基础攻击·横扫。
7. 刻印能力出招前统一 0.4s 蓄势（站定 + 红色扩散环）；蓄势 / 前摇期间站定（横扫锁定朝向，其余持续面向玩家）。

超过 1000×1.3 用 Dash 拉近等阈值均为 `EditDefaultsOnly` 字段（`AIRangedMin = 600 / AIRangedMax = 1000 / AIMeleeRange = 200 / AIApproachTolerance = 60 / AICastBusyTime = 0.25 / AIThreatMemory = 0.6 / AIFarDashFactor = 1.3`）。旧 `Tags.AI.Range` 读取处按 Ranged 兼容。

### 4.3. 行为标签定义

见 2.4.2 的标签表。补充：

- 12 枚 C++ 刻印在构造函数末尾 `ApplyAITags` 写入三档（普攻 / 技能 / 位移）标签，见 7.2。
- 仅本位槽刻印的 `RunningConfiguration.BaseTags` 参与决策；变位标签忽略。
- 标签同时供 HUD 展示（Boss 行为标签可读）。

### 4.4. Boss 特异化

`AC_GlyphMonsterCharacter` 在通用刻印怪基础上增加：

- **体型数值**（按 小 / 中 / 大 / 巨，索引 0~3）：

| 项 | 小 | 中 | 大 | 巨 |
|---|---|---|---|---|
| 移速（`BossMoveSpeeds`） | 600 | 560 | 530 | 500 |
| 范围倍率（`BossRangeScales`） | 1.3 | 1.5 | 1.8 | 2.2 |
| 伤害倍率（`BossDamageScales`） | 0.8 | 1.0 | 1.2 | 1.4 |
| 冷却倍率（`BossCooldownScales`） | 1.5 | 1.6 | 1.8 | 2.0 |

  `ModifyGlyphRunningContext` 在 `BuildRunningContext` 之后按体型改写判定范围、伤害与冷却（冷却下限 3s）；Boss 化数值只作用于 Boss。
- **基础攻击**（Boss 自带、不占槽、无刻印也能打，吃体型范围倍率）：
  - 横扫：前方 100° 扇形 320，伤害 6，CD 2.5s，前摇 0.45s（红色扇形预警，朝向锁定）；
  - 震地：自身 360° 环 400，伤害 8，CD 6s，前摇 0.55s（红色脉冲环预警）；
  - 命中后停顿 0.25s；只在玩家进入范围时使用（不主动追人）。
- **走位 / 避障**：见 4.2。
- **外观**：几何体（方身 + 核心 + 王冠角）+ 主导元素色染色（`SetBossVisualTint`）+ 脚下主导色环 + 头顶血条。
- **生命初始化兜底**：`ApplyInitialAttributes` 在 `BP_BeginInit` 后用 `GE_Init` 兜底（避免 MaxHealth=0 时 ApplyHealthScale 失效）。

---

## 5. 环境与表现系统

### 5.1. 场景结构

场景为单一后室风格封闭空间，层数切换以坠落转场实现（`Fall` 阶段 0.5s）。

### 5.2. 环境异化系统

环境异化通过材质参数与后处理驱动，从墙纸剥落、灯光频闪，到表面渗液、边界消融、空间扭曲逐层递进。每五层触发随机环境异象，包括光源衰减、重力偏移、空间错位等，持续整层（目标形态，尚为扩展设计）。

**当前实现**：
- 每层通过 `FLayerConfig` 覆盖方向光颜色 / 强度与雾颜色 / 密度（5 层表见 2.9），由 GameMode 按类查找地图中的方向光与指数高度雾并写入。
- 异象仅实现 `Dusk`（第 5 层，C++ 生成 unbound 后处理体积：降饱和、偏紫 / 品红、暗角；离开 / 重开自动清理）；调试命令 `Glyph.Anomaly Dusk|None` 可即时预览。
- 更丰富的层环境递进（曝光 / 暗角 / 色调插值等）与随机异象为后续扩展。

### 5.3. 视觉反馈规范

- **元素色板**（灰盒统一）：火 `(1.0, 0.25, 0.1)`、水 `(0.1, 0.45, 1.0)`、风 `(0.2, 0.9, 0.35)`、土 `(0.75, 0.55, 0.2)`；形状表类型（弧 = 挥斩 / 锥形，线 = 突刺 / 拖尾，环 = 扩散爆发，球 / 罩 = 防御或场），不承载元素语义。
- **刻印怪外观**：发光颜色体现信息素与抗性，体型体现刻印数与大类型，具体刻印在战斗中揭示。
- **信息素累积与吸收**：HUD 元素分色信息素条；Boss 吸收信息素发生在 Boss 波开始的转场里。
- **词条获取**：爆装时展示词条类型与数值，越深词条数值越高。
- **顿悟触发**：小怪波概率触发与 Boss 必触发有明确界面反馈（顿悟界面）。
- **抗性警示**：刻印怪抗性以主导色染色 + 发光颜色体现。
- **小怪**：4 种颜色区分（近战橙红 `(1, 0.3, 0.12)` / 远程青蓝 `(0.15, 0.6, 1)` / 冲锋土黄 `(0.85, 0.62, 0.18)` / 自爆紫红 `(0.72, 0.12, 0.58)`）；前摇统一红色预警；近战扑击 / 冲锋橙色碰撞球；头顶血条。
- **Boss**：几何体外观 + 主导色染色 + 脚下主导色环 + 红色扇形 / 脉冲环预警 + 头顶血条。

### 5.4. 刻印灰盒表现（C++）

刻印灰盒表现已全部内置 C++（`Glyph/VFX/`），编辑器侧只保留 3 个材质；不依赖蓝图 / Niagara 资产。

| 文件 | 职责 |
|---|---|
| `VFX/C_GreyFxActor.h/.cpp` | 1 个参数化特效 Actor（样式：Arc / Line / Burst / Shield / ChargeRing / Halo / Pip）；Engine BasicShapes + MID 设参 + Tick 缩放淡出；Halo `SetProgress()`（径向填充 / 亮闪）、Pip `SetLit()`（连烽层数） |
| `VFX/GreyVfx.h/.cpp` | 色板与 `GetGlyphColor`；材质 / MID 构造；各原型生成函数；HitSpark（小球闪 + 小环，0.2s）；逐刻印事件路由 `HandleGlyphVisualEvent` |
| `VFX/C_GreyVfxComponent.h/.cpp` | 挂在 `AC_PlayerCharacter`：蓄力 Halo 驱动（读 `GIC->IsCharging() / GetChargeProgress01()`，蓄满 / 松开亮闪）+ 连烽 5 层头顶火点（读 `GetBeaconStacks()`） |
| `UC_GlyphBase` | `OnTimelineNotify`（默认路由 `HandleGlyphVisualEvent`，`Begin` 生成 Halo、`End` 销毁）/ `OnDamageDealtNotify`（默认 HitSpark）；`GreyVfxHalo / GreyVfxShield` 临时引用 |
| `Actors/*` | 生成物默认灰盒外观（投射物 / 场 / 粉尘 / 召唤物） |

**材质契约**（编辑器侧唯一保留项）：

| 资产路径 | C++ 写入的参数 |
|---|---|
| `/Game/Game/VFX/Materials/M_Grey_Unlit` | `Color`、`Opacity`、`EmissiveBoost` |
| `/Game/Game/VFX/Materials/M_Grey_Opaque` | `Color`、`EmissiveBoost` |
| `/Game/Game/VFX/Materials/M_Grey_RadialMask` | `Color`、`Opacity`、`EmissiveBoost`、`AngleFraction`、`InnerRadius`、`OuterRadius` |

- 材质缺失 / 改名时 C++ 回退 `BasicShapeMaterial`（不崩但无元素色）。
- 控制台 `Glyph.GreyVfx 0/1`（默认 1）：整体关闭 / 打开灰盒表现。
- 表现原则：判定即表现（判定形状在判定位置一次短促闪光，尺寸直接取 `RunningConfiguration.CollisionSize / MoveFactor / EffectTime`）；按下即有反馈（执行期间角色脚下常驻元素色 Halo）；级差只改数量与尺寸。

---

## 6. 技术架构

### 6.1. 项目结构

```
Glyph/Source/Glyph/
  Public|Private/
    Ability/          C_AttributeSet（伤害结算 / 击杀归因）、C_GameplayAbility（功能槽 Ability 壳）、C_Tags
    Character/        C_BaseCharacter（状态层 / 护盾 / 移速 / 阵营 / 受击回调 / 击退）
    Player/           C_PlayerCharacter（双视角 / 体力冲刺 / 灰盒组件）、C_PlayerController、C_PlayerState
    Enemy/            C_EnemyBase、C_SmallMobCharacter、C_SmallMobTypes（4 种小怪）、C_SmallMobProjectile、
                      C_GlyphMonsterCharacter（Boss / 七标签决策）、C_EnemyHealthBar（头顶血条）
    Glyph/
      C_GlyphBase             刻印基类 + 配置/时间轴结构体 + BuildRunningContext / SettleGlyphCharge
      C_GlyphInventoryComponent  库容 / 槽位 / 蓄力 / 输入窗口 / 融合 / 预设 / 掉落获取
      C_FusedGlyph            融合刻印包装
      C_GlyphSpawnActor       生成物基类
      C_GlyphAffixData        词条表行与抽取（RollGlyphAffix / GetAffixTierForLayer）
      Glyphs/                 C_Glyph_FireScar / EmberShard / Dewdrop / Soak / Zephyr / Rift /
                              Gravel / Slab / Terracotta / TideMist / Echo / BeaconFire
      Actors/                 C_GlyphProjectile / C_GlyphField / C_GlyphDust / C_GlyphSummonActor
      VFX/                    C_GreyFxActor / GreyVfx / C_GreyVfxComponent
    Map/              C_GameMode、C_GameState、C_GameFlow（EGamePhase / FLayerConfig / 结算结构）、
                      C_LayerBalance（5 层平衡表）、C_PheromoneData、C_GlyphSaveGame
    UI/               C_UIComponent + 纯 C++ 控件树（见 6.3.9）+ GlyphUIUtils.h
    Test/             C_TestRangeGameMode、C_TargetDummy
    Tests/            Glyph 自动化测试（22 项）
    Debug/            C_GlyphDebugCommands（Glyph.* 调试命令）

Glyph/Content/Game/
  AbilitySystem/      BP_GA_Attack / BP_GA_Skill / BP_GA_Move；GE_Damage / GE_Init / DOT / Cooldown / State / Buff / Heal
  Data/               DT_Affix（词条池 18 行）、DT_Glyph
  Map/                MainMap、TestRange、BP_C_GameMode
  Player/             BP_C_PlayerCharacter / BP_C_PlayerController / BP_C_PlayerState
  VFX/Materials/      M_Grey_Unlit / M_Grey_Opaque / M_Grey_RadialMask
```

### 6.2. C++/蓝图分工

| 模块 | C++ | 蓝图 |
|---|---|---|
| 刻印基类与库存 | 全部逻辑：库容 / 槽位 / 时间轴 / 输入 / 融合路由 / 预设 / 蓄力 / 掉落获取 | 刻印蓝图子类仅可覆盖表现钩子与默认值（非必需） |
| 12 枚刻印 | C++ 类构造函数写数值 + 逻辑 + 灰盒表现 | 可选子类（覆盖表现 / 参数） |
| 词条系统 | `FGlyphAffix`、`RollGlyphAffix`、装配 | `DT_Affix` 行数据 |
| 信息素系统 | `AC_GameState` 层内账户、击杀归因、权重、抗性 | — |
| 敌人与 AI | 小怪 4 类 + Boss 七标签决策 + 基础攻击 + 外观 | — |
| 流程 / 关卡 | `AC_GameMode` / `C_GameFlow` / `C_LayerBalance` / 存档 | `BP_C_GameMode` 仅作地图引用（默认值被 C++ 覆盖） |
| 双视角 | 相机组件与输入切换（C++） | — |
| UI | 纯 C++ 控件树（10 个控件），`C_UIComponent` 统一管理 | — |
| 战斗数值资产 | 无 | `GE_Damage / GE_Init / DOT / Cooldown / State / Buff / Heal`、`BP_GA_*` |
| 灰盒表现 | `GreyVfx` 全 C++ | 仅 3 个材质 |

### 6.3. 核心类设计

#### 6.3.1. UGlyphInventoryComponent（库容管理）

职责：持有 8 格库容、三槽两位格配置、刻印等级与词条、残响转化、槽位配置预存与瞬切、重复获取 / 满库获取、容量 / 唯一性校验、空槽回退、蓄力调度、输入窗口、执行状态与清理。

关键常量 / 字段：`MaxGlyphInventorySize = 8`；`DefaultGlyphClass`（空普攻 / 位移回退用默认刻印类，不占库容、不显示在库存）；`PresetCooldownSeconds = 5`；每槽运行时状态 `FGlyphSlotRuntimeState[7]`（执行刻印 / Ability、输入按住、蓄力、输入窗口）。内部 `FGlyphSlotPreset Preset` 单套预设（6 个放置位弱引用 + `bSaved`）。

关键接口（均已实现）：

- 库容：`AddGlyph`、`RemoveGlyph`、`RemoveAllGlyph`、`GetGlyphCount`、`GetGlyph`、`SetGlyphType`、`UnequipSlot`、`GetSlotContent`。
- 激活与执行：`ActivateSlotGlyph(SlotType, Ability)`、`NotifyAbilityEnded(Ability)`、`GetExecutingGlyph`、`IsGlyphExecuting`。
- 蓄力：`FinishChargeForSlot / TickChargeForSlot / AbortChargeForSlot`、`EndRunningCharge`、`IsCharging() / GetChargingGlyph() / GetChargeProgress01()`。
- 输入：`HandleSlotInputPressed / HandleSlotInputReleased`、`IsSlotInputHeld / GetSlotHeldDuration`、`OpenInputWindow / CloseInputWindow / CloseInputWindowsOwnedBy`、`HandleOwnerDamagedInterrupt`。
- 掉落获取：`RequestAcquireGlyph`（返回 `EGlyphAcquireResult`：Added / PendingDuplicate / PendingFull / Failed）、`ResolvePendingKeepOld / ResolvePendingReplaceOld / ResolvePendingDiscard / CancelPendingAcquisition`、`HasPendingAcquisition / GetPendingGlyph / GetPendingReason / GetPendingDuplicateOf`；内部 `ConvertGlyphToResonance`（融合刻印按主源 + 副源各 +1）。
- 顿悟：`CanUpgradeGlyph / UpgradeGlyph`、`CanFuseGlyphs / FuseGlyphs`。
- 预设：`SavePreset`、`HasSavedPreset`、`CanApplyPreset`、`ApplyPreset`、`QuickSwitchPreset`、`GetPresetCooldownRemaining`、`GetPresetSlotContent`。
- 融合：`ResolveSlotRouting`（激活 / 绑定 / 解绑共用，见 2.3.4）。
- 测试关卡：`SetSlotGlyphDirect / ClearSlotDirect`（沙盒直放，不占库容）、`SetIgnoreCooldown / IsIgnoringCooldown / ClearCooldownEffects`。
- 事件：`OnGlyphInventoryChange / OnGlyphTypeChange / OnGlyphAcquirePending / OnGlyphAcquireResolved / OnGlyphAcquired / OnGlyphResonance / OnGlyphPresetChanged`。

#### 6.3.2. UGlyphBase（刻印基类）

职责：刻印基础信息、三级配置表、时间轴与连段、输入钩子、事件广播 / 接收、变位预处理、槽位效果、工具函数、执行清理。

关键字段：`GlyphID` / `GlyphName` / `GlyphAttribute` / `MaxLevel` / `CurrentLevel` / `Affixes` / `GlyphType`；`LevelConfigurations`（`TArray<FGlyphLevelConfig>`）；`AttackConfiguration / SkillConfiguration / MoveConfiguration`（L1 镜像）；`RunningConfiguration`；`OwningAbility`（弱引用）；`bInterruptOnDamaged`；冷却 / 伤害 GE 覆盖（`AttackCooldownEffect / SkillCooldownEffect / MoveCooldownEffect / DefaultDamageEffect`）；生成物外观类（`ProjectileClass / FieldClass / DustClass / SummonClass`）。

关键接口：见 3.1 / 3.8 工具函数列表。

#### 6.3.3. UAttributeSet（属性集）

职责：`Health`、`MaxHealth`、`IncomingDamage` 元属性、四种元素抗性；`PostGameplayEffectExecute` 统一处理伤害结算（抗性 → 免伤 / 易伤×减伤 → 护盾 → 受击通知 → 扣血 → 死亡 + 击杀归因 `FGlyphKillSource`）。

- 灵感值不存在；顿悟由概率 / 必触发控制。
- 词条数值不进入 AttributeSet，由刻印词条字段在装配 RunningConfiguration 时读取。
- 抗性默认 0；刻印怪生成时按吸收信息素占比写入四种抗性（0~0.6）。
- 临时状态 / 护盾 / 移速 / 常驻减伤 / 受击回调整体在 `AC_BaseCharacter` 状态层（见 3.6）。

#### 6.3.4. 敌人类拆分

```
AC_BaseCharacter（状态层 / 护盾 / 移速 / 阵营 / 受击回调）
└── AC_EnemyBase（共享：ASC / AttributeSet、死亡、击杀归因）
    ├── AC_SmallMobCharacter（固定小怪：C++ 状态机 + 几何体外观；4 个子类 Melee/Ranged/Charger/Bomber；不持有 Inventory）
    └── AC_GlyphMonsterCharacter（刻印怪 / Boss：Inventory、三槽、体型 / 变位槽、七标签 C++ 决策、基础攻击、走位避障）
```

- 小怪与刻印怪共享 `AC_EnemyBase` 的生命、死亡、受击、信息素接口；`EnsureInitialAttributes`（GE_Init 兜底）与 `ApplyDamageEffectTo` 复用。
- 两者均挂 `C_EnemyHealthBar`（C++ 屏幕空间血条）。
- `AC_EnemyCharacter`、`AC_Pheromone`、旧 BP 敌人链与行为树资产已删除。

#### 6.3.5. 融合刻印 UC_FusedGlyph

融合刻印是 `UC_GlyphBase` 的包装对象，持有主源与副源的引用：

- `MainGlyph`：提供三套本位配置、等级与词条；
- `SecondaryGlyph`：仅提供变位逻辑；
- 槽位路由由 `UC_GlyphInventoryComponent::ResolveSlotRouting` 统一解析（融合作为本位 / 融合作为变位 / 叠加外部变位，见 2.3.4）；库存激活不再直接走包装对象，包装对象自身保留 `PreProcessContext` 等接口兼容；
- 融合刻印占 1 个库容格，不可再融合或升级；
- 主源 / 副源在融合时确定，源刻印从库容移除并由融合对象持有，融合对象销毁时一并释放；
- 显示名 `主源 + 副源`；`GlyphID = Main+Secondary`。

#### 6.3.6. 信息素 FPheromoneData / AC_GameState

- `AC_GameState` 持有本层 `FPheromoneData` 账户：`AddPheromoneKill(Attribute, GlyphID, SlotType, Amount, KillCount)`、`AbsorbPheromone()`、`ClearPheromone()`、`GetPheromoneAmount / GetPheromoneTotal`、`OnPheromoneChanged`。
- `FPheromoneData`：`Amounts`（`TMap<EGlyphAttribute, float>`）、`TotalAmount`、`KillRecords`（`FPheromoneKillRecord{ Attribute, GlyphID, SlotType, Count }`）；`Add / AddKill / Clear / Absorb / GetAmount / GetKillCount(SlotType, GlyphID) / GetSlotKillTotal(SlotType)`。
- 小怪波击杀时经 `AC_GameMode::AddPheromoneForKill(FGlyphKillSource)` 写入（仅 `MobWave` 计入）；进入 `LayerStart` 清空残留。
- Boss 波开始时 `AbsorbPheromone()` 快照并清零 → `AbsorbedPheromone`；生成 Boss 时用于抗性与各槽加权。
- 同时持有流程状态：`SetFlowState(Layer, Phase)` + `OnFlowChanged`（UI / 相机等订阅）。

#### 6.3.7. 流程与关卡 AC_GameMode / C_GameFlow / C_LayerBalance

- **`C_GameFlow.h`**：`EGamePhase`（11 个阶段）；`EBossSize`（Small/Medium/Large/Giant）；`FBossSizeWeights`；`FLayerConfig`（`MobCount / MobWeight / MobHealthScale / BossHealthScale / BossSizeWeights / bEnableVariantSlot / AnomalyType / 灯光与雾覆盖字段`）；`FRunResonanceGain`；`FRunResultSummary`；`FGameFlowChanged`。
- **`AC_GameMode`**：流程（`StartFlow / EnterLoop / SetPhase / SkipTransition / ForcePhase / CompleteEpiphany / TriggerEpiphany / HandlePlayerDeath / RequestRestart / ReturnToStartScreen`）；阶段计时（`LayerStartDelay / InitialEquipDuration / BossTransitionDuration / BossSpawnDelay / FallDuration`）；波次与 Boss 生成（`SpawnBoss`：体型抽取 → 功能槽按体型开放 → 变位槽（L5 大 / 巨）→ 各槽加权重无放回抽取 + 词条 → `ApplyBossConfiguration` → 层 × 体型生命 → 抗性 → 主导色染色）；初始池（`BeginInitialPoolSelection / ConfirmInitialGlyph / ConfirmRandomInitialGlyph / GetInitialPoolOptions / IsInitialPoolUnlocked / UnlockAllInitialPoolOptions`）；掉落（`TryRollMobDrop / GrantPlayerGlyphDrop`）；元进度（`AddResonance / GetResonanceCount / SaveMetaProgress / ClearMetaProgress`）；结算（`BuildRunSummary / GetRunSummary / ConvertInventoryGlyphsToResonance`）；`ApplyCppDefaultConfig()`（C++ 平衡表接管）；`SetCurrentLayer / GetLayerConfigs`；`RandomStream` / `SetRandomSeed`。
- **`C_LayerBalance.h/.cpp`**（`namespace GlyphBalance`）：`InitialPoolUnlockResonance = 5`、`MobGlyphDropChance = 0.4f`、`BuildDefaultLayers()`、`BuildDefaultGlyphWeightPool()`、`BuildDefaultInitialPoolEntries()`。

#### 6.3.8. 存档 UGlyphSaveGame

`UGlyphSaveGame : USaveGame`：`SaveVersion = 1`、`Resonance`（`TMap<FName, int32>`）、`UnlockedInitialPool`（派生的初始池解锁缓存）、`bHintsSeen`；`GetResonance / GetTotalResonance / AddResonance / SaveToSlot / LoadFromSlot`（槽位默认 `GlyphMeta`；缺失 / 类型不符 / 版本不符回退默认对象并记日志）。死亡 / 通关 / `EndPlay` 时写盘。

#### 6.3.9. UI 控件、测试关卡与调试

**UI（全部纯 C++ 控件树，`C_UIComponent` 统一创建与管理）**：
`C_StartScreenWidget`（开始界面）、`C_GlyphInitialPoolWidget`（初始池）、`C_GlyphInventoryWidget`（刻印库 / 瞬切面板：中间 8 格库存 + 右侧 6 放置位 + 左侧预设 6 格只读 + 保存按钮 / 状态行）、`C_GlyphDetailWidget`（刻印详情）、`C_GlyphAcquisitionDialogWidget`（重复 / 满库获取弹窗）、`C_GlyphEpiphanyWidget`（顿悟：融合 / 升级 / 跳过）、`C_GlyphCodexWidget`（残响图鉴 + 清理存档）、`C_RunResultWidget`（死亡 / 通关结算）、`C_CombatHUDWidget`（HP / STA 体力条 / 冷却 / 层数阶段 / 波次 / 提示 / 装配与 Boss 倒计时）、`C_TestRangeWidget`（测试关卡底部 6 格编辑条 + 工具列）。`C_UIComponent` 负责显隐、模态输入 / 光标恢复、`ShowNotice` 提示。

**测试关卡**（`Test/C_TestRangeGameMode` + `C_TargetDummy`）：独立 GameMode（不弹初始池 / 无波次），中心 1000 血靶子（死后 2s 重生）、Tab 进出编辑模式、底部 3 槽 × 2 位 6 格点选（全部刻印 × Lv1~3，覆盖 / 清空）、工具列「生成靶子 (100血)」（环形布点、不重生）与「无CD：开/关」。命令 `Glyph.TestRange` 进入。

**调试**（`Debug/C_GlyphDebugCommands.cpp`，非 Shipping）：`Glyph.Validate`、`Glyph.Grant / GrantAll / Place / Fuse / Drop / Seed / Reset / KillAll / Phase / Layer / LayerConfig / BossSize / Anomaly / Pheromone / PheromoneKill / InitialPool / Resonance / UnlockAll / Preset / Sprint / TestMob / TestSlot / TestDummy / NoCD / Menu / Codex / EnterLoop / ReturnToStart / Restart / ClearSave / KillPlayer` 等。

### 6.4. 数据驱动配置

#### 6.4.1. 刻印生成物上下文 FGlyphSpawnActorContext

字段：`Damage`、`DamageAttribute`（None 时回退 `RunningConfiguration.DamageAttribute`）、`Size`、`FireSpeed`、`Range`、`KnockbackDistance`。

- 当前仅保留变位可修改的通用项；旧 BP 生成路径的偏移 / 旋转 / 覆盖原点 / 生成类型 / 环绕参数等字段已删除。
- 生成物伤害由 `SpawnActorContext.Damage` 单独计算（`SpawnActorDamage` 词条 / 蓄力 `SpawnActorDamageRate` 作用于此）。

#### 6.4.2. 刻印蓄力上下文 FGlyphChargeContext

每段字段：`ChargeTime`、`DamageRate`、`CollisionSizeRate`、`SpawnActorDamageRate`、`SpawnActorSizeRate`、`SpawnActorSpeedRate`、`SpawnActorRangeRate`、`KnockbackDistance`。

`FGlyphConfigurationContext.ChargeContexts` 为 `TArray<FGlyphChargeContext>`。运行期的蓄力索引 / 开始时间由 InventoryComponent 每槽状态保存，不进入配置结构。蓄力结算由 `SettleGlyphCharge(Context, ChargeTime)`（`C_GlyphBase.cpp`）统一完成，满段叠加 `KnockbackDistance`。

#### 6.4.3. 刻印配置上下文 FGlyphConfigurationContext

字段（仅通用、可被变位修改的项）：`Cooldown`、`Damage`、`DamageAttribute`、`CollisionSize`、`HitBoxForwardOffset`、`HitBoxElevationOffset`、`bIgnoreObstacle`、`EffectTime`、`MoveFactor`、`IgnoreResistanceChance`、`SpawnActorContext`、`ChargeContexts`、`BaseTags`。

- 刻印独有数值（分级参数、数量、半径、变位倍率等）放在各刻印自身的 `LevelParams` / 成员，不进配置上下文。
- 口径：`Damage` 用于本位直接命中 / AoE / 场 tick / DoT；`SpawnActorContext.Damage` 用于投射物 / 环绕物 / 召唤物；`CollisionSize`（盒：X 长 Y 宽 Z 高；球 / 线：X 半径 / 长度；场：X 半径）、`EffectTime`、`MoveFactor` 只在逻辑实际读取的槽配置填写；输出伤害属性统一取 `RunningConfiguration.DamageAttribute`（None 回退刻印 `GlyphAttribute`）。
- `RunningConfiguration` 是同结构的运行时副本：`BuildRunningContext(BaseGlyph, VariantGlyphs, SlotType, Level, Affixes)` 取 `LevelConfigurations[Clamp(Level,1,3)-1]` 对应槽配置 → 词条 → 各变位 `PreProcessContext`（逐个保护 `Cooldown` / `BaseTags`）→ `ClampConfigurationContext` →（运行时）蓄力结算后再钳制。
- 变位的常驻被动不写进配置上下文：由 `ApplySlotEffect / RemoveSlotEffect`（槽位效果）实现，例如轻风变位位于变位槽期间移速 +10/12/15%、岩片变位移速 ×0.90/0.88/0.85 且 L3 常驻减伤 15%。
- 变位写入保护：`Cooldown`、`BaseTags` 不可被变位改写（写入被忽略并记日志）。

#### 6.4.4. 刻印事件上下文 FGlyphEventContext

字段：`BaseGlyph`、`EventLocation`、`EventToward`、`HitActor`、`EventMagnitude`（OnHit 时填充本次命中伤害量）。

事件上下文为只读通知数据；不包含当前伤害、浮点参数映射或对象参数映射，变位不修改事件上下文。数值修饰在 `PreProcessContext` 阶段完成。

#### 6.4.5. 词条 FGlyphAffix

- `AffixType`：词条类型，`EGlyphAffixType` 枚举（`Damage / CooldownReduction / CollisionSize / SpawnActorDamage / EffectTime / MoveFactor`）。
- `Value`：数值（小数表示百分比，0.1 = +10%）。
- `Tier`：词条档位（1~3）。
- `DT_Affix` 行结构 `FGlyphAffixRow{ AffixType, Tier, MinValue, MaxValue }`（6 类 × 3 Tier = 18 行）；`RollGlyphAffix(Table, Layer, Random, OutAffix)` 按层（`GetAffixTierForLayer`：1~2 → 1、3~4 → 2、≥5 → 3）均匀抽取。
- 刻印实例保存抽取结果（`Affixes`）；Demo 每枚刻印 1 条属性词条；融合继承主源词条。

#### 6.4.6. 信息素 FPheromoneData

- `TMap<EGlyphAttribute, float> Amounts`：本层各元素累积量。
- `TotalAmount`：本层总量，用于计算占比。
- `TArray<FPheromoneKillRecord> KillRecords`：击杀归因记录（`Attribute / GlyphID / SlotType / Count`）。
- `Add(Element, Amount)`、`AddKill(Attribute, GlyphID, SlotType, Amount, KillCount)`、`Clear()`、`Absorb()`（返回快照并清空）、`GetAmount / GetKillCount / GetSlotKillTotal / IsEmpty`。
- 由 `AC_GameState` 持有。

#### 6.4.7. 槽位预存 FGlyphSlotPreset

- 6 个放置位的刻印实例弱引用 + 占用标记；单套预设（`bSaved`）。
- 切换 / 应用时校验引用是否仍在库容、未被融合或舍弃；失败拒绝切换。
- 瞬切冷却 5 秒（可调）；`QuickSwitchPreset` 互换当前 ↔ 预设（见 2.3.6）。
- 不写入存档（跨局不保留）。

#### 6.4.8. 数据表与数据资产分工

| 数据 | 载体 | 说明 |
|---|---|---|
| 刻印行为配置 | C++ 刻印类构造函数默认值（`LevelConfigurations` / `LevelParams`）+ 蓝图子类默认值 | 核心技能逻辑与全部数值参数；不放入 DataTable |
| 刻印展示名 | `UC_GlyphBase::GetDisplayNameForID` 内置 12 枚中文名表 | 融合显示名 = 主源 + 副源 |
| `DT_Glyph` | DataTable（12 行） | 资产保留；当前玩法逻辑不读取（展示名 / 图标由 C++ 名表与灰盒 VFX 承担） |
| 词条池 | `DT_Affix` | `FGlyphAffixRow`：6 类词条 × 3 Tier = 18 行；GameMode 构造默认加载 |
| 关卡 / 层配置 | `GlyphBalance::BuildDefaultLayers()`（C++）+ `FLayerConfig` | 5 层：数量 / 配比 / 生命倍率 / 体型权重 / 环境 / 异象 / 变位槽 |
| 刻印权重池 / 初始池 | `GlyphBalance::BuildDefaultGlyphWeightPool / BuildDefaultInitialPoolEntries` | 12 枚权重各 1；初始池 4 默认 + 8 解锁 |
| 流程 / 规则参数 | `AC_GameMode` / `AC_PlayerCharacter` / `AC_GlyphMonsterCharacter` / `UC_GlyphInventoryComponent` 的 `EditDefaultsOnly` 字段 | 可被 BP 默认值覆盖（如 `MobGlyphDropChance` 由 C++ 覆盖为 0.4） |
| 残响 / 初始池解锁 | `UGlyphSaveGame`（SaveGame，槽 `GlyphMeta`） | 序列化持久化 |

> 原则：核心行为配置跟随刻印 C++ 类（字段可被 BP 默认值覆盖）；DataTable 只承担可批量编辑的静态数据（当前仅 `DT_Affix`）；关卡 / 平衡表在 C++ 默认表，`bUseCppLayerConfig = true` 时覆盖 BP 旧值。

### 6.5. UI 架构

- 开始界面：标题、元进度摘要（总残响 / 初始池解锁数 / 层数）、按钮「进入循环 / 残响图鉴 / 退出游戏」。
- 初始池弹窗：12 项（4 默认 + 8 锁定「需自身残响 5」）；确认后提示 5 秒装配时间。
- 刻印库 / 瞬切面板（纯 C++，锚定右上）：中间 8 格库存（显示名 / 等级 / 元素 / 融合标记 / 放置位）；右侧 6 放置位竖排可点选（选中后点库存放入；再点同刻印卸下；占用按 `SetGlyphType` 交换）；左侧 6 格只读显示已保存预设的 6 个放置位；底部「保存为瞬切」按钮 + 状态行（预设状态、冷却倒计时、当前选中槽位、最近操作 / 拒绝原因）。
- 刻印详情：名称、元素、描述、图标、等级、词条、当前位置。
- 重复二选一与满库：保留旧刻印 / 换新刻印；满库舍弃 / 取消；被放弃刻印提示转残响。
- 顿悟界面：融合 / 升级 / 跳过；融合时先选主源，再选同级不同刻印的副源；显示结果预览（等级 / 词条继承主源，不可再融合 / 升级）。
- 残响图鉴：展示已解锁残响与初始池选项；「清理存档」二次确认。
- 结算界面：死亡 / 通关共用；层数、残响收获逐枚明细、总残响、新解锁初始池；「回到开始界面 / 再来一局」。
- 战斗 HUD：HP、STA 体力条、三槽冷却、层数 / 阶段、剩余波次、信息素分色累积条、HUD 提示（获得刻印 / 残响 / 瞬切结果）、装配与 Boss 生成倒计时。
- 测试关卡：底部 6 格编辑条 + 点格锚定弹窗 + 测试工具列。

---

## 7. 开发计划

### 7.1. 开发里程碑

- **M0 基线修复**（已完成）：修复已知 bug；实现库容 8 格与唯一性；确定事件 / 配置预处理口径；更新文档与工具。
- **M1 单层纵向切片**（已完成）：跑通"小怪波 → Boss 波 → 顿悟 → 坠落"；空槽回退、敌人拆分、基础信息素、双视角、HUD。
- **M2 组合与成长**（已完成）：刻印数据模型（三级配置 / 词条 / 12 枚 C++ 刻印）、重复二选一、等级 / 词条、融合、残响、存档、槽位预存 / 瞬切与界面。
- **M3 内容与敌人扩展**（已完成 Demo 范围）：12 枚刻印、5 层、环境灯光 / 雾与 Dusk、体型 / 变位槽（简化规则）、C++ 七标签 AI、小怪 4 种、灰盒表现、测试关卡。
- **M4 打磨与交付**（未完成）：引导与平衡、独立打包、性能优化、配置校验、测试与验收记录。

后续扩展（不阻塞 Demo）：轮次 1~2 引导、正式美术、多只 Boss 稍弱、完整变位槽阶表、随机环境异象、状态对 AI 的行为响应、体系选择 / 第四槽 / 宝物等。

### 7.2. 刻印清单与实现阶段

**已实现 12 枚（C++ 类，`Glyph/Glyphs/`；三槽本位 + 一套变位 + 灰盒表现；三档 AI 标签见下表）**：

| # | 名称 | GlyphID | 元素 | 普攻 / 技能 / 位移 标签 | 默认初始池 |
|---|---|---|---|---|---|
| 1 | 火痕 | FireScar | 火 | Melee / Ranged / Dash | 默认 |
| 2 | 燃屑 | EmberShard | 火 | Melee / AOE / Escape | 需自身残响 5 |
| 3 | 露珠 | Dewdrop | 水 | Ranged / AOE / Escape | 默认 |
| 4 | 浸润 | Soak | 水 | Ranged / Heal / — | 需自身残响 5 |
| 5 | 轻风 | Zephyr | 风 | Ranged / AOE / Dash | 默认 |
| 6 | 间隙 | Rift | 风 | Melee / Melee / Dash | 需自身残响 5 |
| 7 | 沉砾 | Gravel | 土 | Ranged / AOE / Dash | 默认 |
| 8 | 岩片 | Slab | 土 | Melee / AOE / — | 需自身残响 5 |
| 9 | 陶俑 | Terracotta | 土 | Ranged / Summon / Escape | 需自身残响 5 |
| 10 | 潮雾 | TideMist | 水 | Melee / AOE / Dash | 需自身残响 5 |
| 11 | 回音 | Echo | 风 | Ranged / Ranged / Escape | 需自身残响 5 |
| 12 | 连烽 | BeaconFire | 火 | Ranged / Ranged / Escape | 需自身残响 5 |

- 覆盖全部七类行为标签（Melee / Ranged / AOE / Dash / Escape / Heal / Summon）与四元素（火 3 / 水 3 / 风 3 / 土 3）。
- 每枚刻印的完整数值表见 `刻印设计.md`（已与 C++ 构造同步）。
- 每枚：Demo 阶段 1 条属性词条；等级上限 3。
- 后续目标 12~16 枚：新增内容优先补 Heal / Summon 语义与元素覆盖、融合边界用例。

### 7.3. Demo 范围

- 5 层，每层"小怪波 → Boss 波"双段（已实现）。
- 每五层一次环境异象：当前为第 5 层 Dusk。
- 一个 Boss 波刻印怪；初版单只，多只稍弱作为扩展。
- 12 枚可组合刻印，词条池仅属性类（已实现）。
- 轮回 1~2 内置引导（未实现）。
- 小怪俯视角与 Boss 越肩双视角（已实现）。

### 7.4. 当前实现状态

> 状态标记：✅ 可用　🟡 部分实现　🔴 未实现

| 模块 | 当前状态 | 状态 |
|---|---|---|
| GAS、属性集、伤害 / 抗性 | 玩家 / 敌人 ASC、元属性伤害、四抗性、状态层（减速 / 禁锢 / 潮湿 / 失明 / 嘲讽 / 隐身 / 免伤 / 减伤 / 护盾）、DOT / Buff GE、近战吸血 | ✅ |
| 刻印基类与三槽两位格 | UC_GlyphBase + 12 个 C++ 刻印类、三级配置表、数据化时间轴、连段、输入管线、变位预处理 / 事件、槽位效果 | ✅ |
| 12 枚刻印 | C++ 实现三槽本位 + 变位 + 灰盒表现；3 槽 × 3 级可触发；`Glyph.Validate` loadedGlyphs=12 | ✅ |
| 库容 / 重复 / 等级 / 词条 | 8 格唯一性、满库舍弃、重复二选一、顿悟升级（上限 3）、`DT_Affix` 词条与按层 Tier | ✅ |
| 信息素 | GameState 层内账户、击杀归因（元素 + 刻印 + 放置槽）、Boss 吸收归零、同元素 ×3、各槽击杀加权（+50%/杀）、抗性按占比 ×0.6 | ✅ |
| 敌人 | 4 种小怪 C++ 状态机 + 几何体外观 + 血条；Boss C++ 七标签决策 + 基础攻击 + 体型数值 + 变位槽 | ✅ |
| 流程 / 波次 / 双视角 / 环境 | 开始界面 → 初始池 → 5s 装配 → 小怪波 → Boss 转场 / 3s 延迟 → Boss 波 → 顿悟 → 坠落 → 结算；5 层 C++ 平衡表 + 层灯光 / 雾覆盖 + L5 Dusk；双视角 0.5s 转场 | ✅ |
| 顿悟 / 融合 / 残响 / 瞬切 | 顿悟（融合 / 升级 / 跳过）、`UC_FusedGlyph` 路由、残响图鉴、初始池解锁、单套预设 Q 瞬切（5s 冷却） | ✅ |
| 存档 | `UGlyphSaveGame`（残响 / 初始池解锁 / 提示标记）；死亡 / 通关 / EndPlay 写盘 | ✅ |
| UI | 纯 C++ 控件树：开始界面、初始池、刻印库面板、详情、获取弹窗、顿悟、图鉴、结算、战斗 HUD、测试关卡编辑条 | ✅ |
| 灰盒表现 | GreyVfx C++ 参数化特效（原型 + 逐刻印路由 + 3 材质）、敌人几何体外观 / 血条 / 预警、蓄力 Halo、连烽层数点 | ✅ |
| 测试关卡 | `C_TestRangeGameMode` + 靶子 + 底部 6 格编辑条 + 生成靶子 + 无 CD 开关 | ✅ |
| 自动化测试 | `Tests/` 22 项（Assembly / Inventory / Fusion / Preset / Save / Pheromone / TestRange） | ✅ |
| 状态对 AI 的行为响应 | 失明 / 嘲讽 / 隐身只施加状态，不改变敌人行为 | 🔴 |
| 引导 / 正式美术 / 多只 Boss / 完整变位阶表 / 随机环境异象 | 未实现（后续） | 🔴 |

---

## 8. 验收清单

### 8.1. 功能验收

**Demo 主流程（已达成）**

- 开始界面 → 进入循环 → 初始池选择（4 默认 + 8 锁定）→ 5s 装配 → 小怪波 → Boss 转场（0.5s 可跳过）→ 3s 延迟 → Boss 波 → 顿悟（融合 / 升级 / 跳过）→ 坠落，依次 5 层；第 5 层通关 → 结算界面；任意阶段死亡 → 结算界面；结算后可「回到开始界面 / 再来一局」。
- 12 枚刻印三槽本位差异与变位生效（预处理 / 事件增量 / 槽位效果）；等级三级；词条按层 Tier。
- 库容 8 格与唯一性；重复获取二选一；满库舍弃；被放弃刻印转残响；顿悟升级（上限 3）；融合（主源本位 + 副源变位，路由见 2.3.4）；残响图鉴 / 初始池解锁；Q 瞬切（单套预设互换、5s 冷却、失效引用拒绝）。
- 信息素：按击杀元素 + 刻印 + 放置槽记录；Boss 吸收归零；同元素 ×3 与各槽击杀加权；抗性按占比（上限 60%）。
- 小怪 4 种固定行为；Boss 七标签决策 + 基础攻击 + 体型 / 变位槽 + 0.4s 蓄势；Boss 血条与元素染色。
- 双视角切换与输入屏蔽；开始 / 结算 / 模态界面输入与暂停；HUD 体力条 / 冷却 / 信息素 / 倒计时。
- 测试关卡：6 格编辑条、全部刻印 × Lv1~3、打靶与重生、生成 100 血靶子、无 CD 开关。

**后续扩展（未达成）**

- 引导（轮回 1~2）；正式美术；多只 Boss 稍弱；完整变位槽五档表；随机环境异象；状态（失明 / 嘲讽 / 隐身）对敌人 AI 的行为响应；6 层以上内容。

### 8.2. 技术验收点

- GAS 功能槽 Ability 仅作入口，业务逻辑在刻印 C++ 类中；12 枚刻印以 `UC_GlyphBase` 为基类、`LevelConfigurations` 三级配置、数据化时间轴驱动。
- 变位 `PreProcessContext` 修改运行配置的链路无泄漏（`Cooldown / BaseTags` 写入保护）；事件上下文保持只读；`BaseEvent` 广播与 Ability 生命周期检测正确；执行令牌保护过期回调。
- 库容 8 格 / 唯一性 / 重复二选一 / 舍弃替换 / 融合路由 / 预设切换均通过校验，不产生半更新状态（预设切换失败回滚快照）。
- 蓄力由 InventoryComponent 独立调度；Ability 结束 / 取消时蓄力中断且不误激活；`SettleGlyphCharge` 结算正确（含 `SpawnActorDamageRate`）。
- 信息素层内账户、仅 MobWave 计入、LayerStart 清空、Boss 吸收归零、同元素 3 倍权重、各槽击杀加权、抗性占比计算正确。
- 状态层 / AttributeSet / GAS tag 职责边界清晰；`IncomingDamage` 结算顺序（抗性 → 免伤 / 易伤×减伤 → 护盾 → 受击通知 → 扣血 / 死亡 + 击杀归因）正确；近战吸血仅玩家方。
- 融合包装对象的主源 / 副源路由、等级 / 词条继承（主源）、不可再融合规则正确；融合参与槽位时多变位来源顺序正确。
- 小怪 4 类与 Boss 七标签 AI 行为符合 4.1 / 4.2；变位标签不参与决策；`bUseCppAI` 停用旧行为树。
- 关卡配置 C++ 表（5 层 / 权重池 / 初始池 / 掉落）正确覆盖 BP 旧值；`Glyph.Validate` 输出 `PASS (loadedGlyphs=12, warnings=0)`。
- 存档序列化（残响 / 初始池 / 提示标记）与版本回退正确；自动化 `Automation RunTests Glyph` 22/22 通过。
- 灰盒表现仅依赖 3 个材质，缺失时回退不崩溃；`Glyph.GreyVfx 0/1` 可整体关闭。

---

## 9. 附录

### 9.1. 术语表

| 术语 | 含义 |
|---|---|
| 刻印 | 构筑基础单元，含本位与变位逻辑，由随机语法与随机词条组成；实现为 `UC_GlyphBase` 的 C++ 子类 |
| 本位 | 技能核心行为骨架，界定"做什么" |
| 变位 | 技能修饰行为模块：通过 PreProcessContext 修改运行配置，或接收本位事件执行增量逻辑，或作为槽位效果常驻 |
| 功能槽 | 普攻/技能/位移三个槽位 |
| 位格 | 每个功能槽的两个位置，槽位一放本位，槽位二放变位 |
| 库容 | 刻印持有上限，固定 8 格 |
| 顿悟 | 触发即用的强化机会，可融合/升级/跳过 |
| 融合主源/副源 | 主源提供本位逻辑、等级与词条；副源只提供变位逻辑 |
| 残响 | 被舍弃/替换/放弃的刻印转化物（游戏结束库存也转化），录入图鉴解锁初始池 |
| 初始池 | 开局可选的初始刻印集合：4 枚默认 + 8 枚需对应刻印自身残响 ≥5 解锁 |
| 信息素 | 小怪波按元素累积的层内账户（含击杀归因：刻印 + 放置槽），Boss 波吸收用于喂养刻印怪 |
| 刻印怪 | Boss 波敌人，复用玩家三槽架构，配置向信息素趋同 |
| 词条 | 刻印的数值附魔，与等级分离，随层数成长（6 类 × 3 Tier） |
| 时间轴 | 数据化技能时序：`FGlyphTimeline`（时长 + 事件时刻 / 名称 / 周期），由 `HandleTimelineEvent` 解释 |
| 连段 | 窗口内再次输入释放下一段的技能（`ComboWindows` + `OpenComboWindow` / `ExecuteComboStage`） |
| 槽位效果 | `ApplySlotEffect / RemoveSlotEffect`：刻印位于槽位期间的常驻被动（轻风 / 岩片变位） |
| 七标签 | Boss AI 行为标签：Melee / Ranged / AOE / Dash / Escape / Heal / Summon |

### 9.2. 设计决策记录

#### 9.2.1. 刻印设计
每枚刻印为一个独立的 C++ 类（`UC_GlyphBase` 子类），本位和变位逻辑写在同一个类中。不复用整枚刻印的逻辑，只复用工具函数。本位执行行为并在关键节点广播事件；变位在激活前通过 `PreProcessContext` 修改运行配置，或通过 `BaseEventReceived` 响应事件做增量逻辑，或通过槽位效果常驻。两者完全解耦，本位不持有变位引用。三个功能槽各有一套本位逻辑，变位只做一套通用于所有槽位。基类提供通用工具函数供刻印调用（碰撞/索敌检测、生成物生成、时间轴、状态施加等），覆盖绝大多数需求。

#### 9.2.2. 刻印基类使用 UObject 而非 AActor
刻印在游戏中无物理实体（无Transform、无碰撞、无模型），仅作为逻辑和数据的容器，因此UGlyphBase继承自UObject而非AActor。此举的核心价值在于生命周期管理的简化，UObject可由UGlyphInventoryComponent直接持有，随组件销毁而自动回收，无需经由UWorld调度；同时避免了AActor所附带的Transform、Component、Tick、Replication等与刻印语义无关的系统性开销，使刻印在架构层面保持纯粹的"逻辑物件"身份，符合其作为技能构筑单元的设计初衷。

#### 9.2.3. 工具函数以基类成员函数提供而非独立组件
工具函数原设计方案为独立的 UObject 组件，由刻印通过 NewObject 创建并持有。实际开发中发现，所有刻印几乎都需要调用这些函数（碰撞检测、生成物生成、状态施加），若拆分为组件，则每枚刻印需额外持有组件引用并管理其生命周期，增加内存开销与使用复杂度。决策将工具函数直接作为 UC_GlyphBase 的成员函数提供。刻印基类 UObject 本身已承载逻辑与数据，工具函数本质上是刻印行为的扩展，归属于基类是自然的职责划分。成员函数调用无额外寻址开销，调用方式简洁（直接调用而非 Component->Function()），且无需额外的组件创建与销毁逻辑。

#### 9.2.4. 功能槽 Ability 作为执行壳
刻印继承UObject而非GameplayAbility，游戏仅提供Attack、Skill、Move三个功能槽Ability作为GAS激活入口。刻印本质是"物品"（可拾取、拖拽、融合、升级、存档），UObject比Ability更适合作为物品载体，且50+刻印若每个都创建一个Ability类将产生大量冗余资产。功能槽Ability为薄壳，激活时调用InventoryComponent->ActivateSlotGlyph(SlotType, this)将自身引用传递给本位刻印，本位刻印通过 `OwningAbility` 调用GAS原生函数，能力与Ability方案完全一致。刻印不持有AbilityRef，仅作为成员弱引用在激活时写入，通过IsValid()检测生命周期，无需手动绑定解绑。本位刻印广播事件时不携带AbilityRef，变位通过InventoryComponent获取本位刻印引用进行交互，保持事件系统的纯净性。变位通过PreProcessContext修改运行配置，或在BaseEventReceived中响应事件，不修改事件上下文。

#### 9.2.5. AbilityTask C++ 中转方案（历史）
开发早期刻印为蓝图子类，而AbilityTask的蓝图节点被BlueprintInternalUseOnly元数据限制，只能在UGameplayAbility内部使用，UObject无法直接调用，因此在UGlyphBase基类中提供C++级别的中转函数（CreatePlayMontageAndWaitTask、CreateWaitGameplayEventTask等），内部调用GAS原生工厂函数并显式调用ReadyForActivation()激活Task。2026-12-20 起 12 枚刻印改为纯 C++（数据化时间轴 + 定时器驱动），2026-12-26 清理旧 BP 兼容层时这些中转函数已删除；此决策保留作历史参考（其中的 ReadyForActivation 教训见 9.3.1）。

#### 9.2.6. 变位影响本位的配置预处理与事件机制
变位对本位的影响采用"激活前配置修改 + 事件挂载增量逻辑"两层机制，管理层覆盖暂不实现；另有槽位效果处理常驻被动。

1. **激活前配置修改（主要方式）**：InventoryComponent 先复制本位刻印的 `FGlyphConfigurationContext` 为 `RunningConfiguration`，再调用变位的 `PreProcessContext(SlotType, Context)` 修改该运行配置，最后才执行本位。变位可修改伤害、碰撞尺寸、生成物数量/速度、效果持续时间、位移系数、蓄力段参数等。本位只读取运行配置，不知道变位存在。
2. **事件挂载增量逻辑（次要方式）**：变位通过 `BaseEventReceived` 监听本位广播的 `OnCast` / `OnHit` / `OnFinish` 等事件，执行额外逻辑（命中后挂 DOT、触发爆炸、播放特效等）。事件上下文只读，变位不修改事件数据。
3. **槽位效果**：`ApplySlotEffect / RemoveSlotEffect`，刻印位于槽位期间的常驻被动（移速 / 减伤等），由库存 `BindGlyph / UnbindGlyph` 调用。
4. **管理层覆盖（暂不实现）**：极端情况下由 InventoryComponent 判断是否由变位接管执行；当前阶段不实现，待有真实需求再引入。

设计原则：本位不持有变位引用且不预留逻辑分支；变位通过修改运行配置或响应事件来影响本位，不直接调用本位内部函数；管理层负责路由决策但不参与业务逻辑。事件上下文只承担通知职责，数值修改统一在激活前完成，避免同一数值存在多个修改入口。

#### 9.2.7. 蓄力系统设计
蓄力系统的设计遵循与刻印系统一致的"数据驱动+事件驱动"原则，核心决策在于不依赖 GAS 的 AbilityTask，而是将蓄力状态交由 UGlyphInventoryComponent 统一调度。理由是刻印本质是 UObject 物品而非 Ability，若为蓄力单独引入 AbilityTask 机制，则每枚刻印的蓄力逻辑将散落在各自 Ability 中，既破坏刻印作为独立单元的封装性，也与"功能槽 Ability 仅作为执行壳"的架构相悖。统一调度确保任意刻印无需额外实现即可获得蓄力能力，符合"刻印作为独立单元"的设计语义。Ability 结束/取消时由 InventoryComponent 中断蓄力并停止蒙太奇；蓄力完成时先检查 `OwningAbility` 有效，再执行激活，避免在 Ability 失效后创建/绑定 AbilityTask。

#### 9.2.8. 元属性伤害处理架构
采用元属性（IncomingDamage）+ PostGameplayEffectExecute 处理伤害，而非使用 GE Modifier 或 ExecutionCalculation。因为伤害来源多样（即时技能、DOT、反射、环境陷阱），若每个来源各自处理抗性和减伤，逻辑将分散在多处，新增伤害类型时必须重复实现相同的修饰公式，维护成本和出错风险随项目扩张线性增长。元属性方案通过 IncomingDamage 作为统一数据管道，强制所有伤害来源（无论 ApplyDamageToTarget 还是 DOT 周期 GE）修改同一属性，在 PostGameplayEffectExecute 中汇集所有伤害进行统一修饰。这种多入口单出口模式将抗性、易伤 / 减伤、护盾、受击通知等公式集中在一处维护，新增伤害来源无需复制任何逻辑。

#### 9.2.9. 小怪不套用三槽架构
小怪为固定设计怪物，行为与外貌固定，降低小怪波复杂度，突出割草爽感；三槽架构保留给 Boss 波刻印怪，形成双段节奏差异。

实现上拆分为 `AC_SmallMobCharacter` 与 `AC_GlyphMonsterCharacter`，两者共享敌人基类：小怪不持有 `UC_GlyphInventoryComponent`，刻印怪持有完整三槽与 `GiveGlyph`。这样 AI、三槽规则和外观逻辑不会混在同一个类中。

#### 9.2.10. 顿悟不可攒、触发即用
顿悟改为概率/必触发，避免玩家囤积资源导致节奏拖沓，强制即时决策，强化 Rogue-like 的随机与取舍。初版参数：小怪击杀约 5% 概率触发（可调），Boss 必触发；触发后只能在融合/升级/跳过中选择，不保留到下一次。

#### 9.2.11. 本版技术方案决策（2026-11-28）

| 决策 | 采用方案 |
|---|---|
| GDD 定位 | GDD 承载完整技术方案；未确认细节集中在 9.4 |
| 变位/事件 | 变位不修改事件上下文；通过 `PreProcessContext` 修改运行配置，`BaseEventReceived` 仅做增量逻辑 |
| 敌人架构 | C++ 拆分小怪类与刻印怪类，共享敌人基类 |
| 数据载体 | 核心行为用结构体 + C++ 类默认值 / 运行上下文；静态内容 / 展示 / 词条池用 DataTable |
| 信息素 | `AC_GameState` 持有层内账户；表现由 HUD 承担 |
| 融合 | `UC_FusedGlyph` 包装对象持有主源/副源；主源本位 + 副源变位 |
| 瞬切 | 预存刻印实例引用，切换校验/失败回滚，5 秒冷却 |
| 蓄力 | InventoryComponent 独立调度；Ability 结束/取消时中断；完成时检查 Ability 有效性 |
| 术语 | 元素保留 Wind/Soil；行为标签采用 Ranged/AOE/Heal/Summon |

#### 9.2.12. 实施期口径（2026-12）

| 决策 | 采用方案 |
|---|---|
| 12 枚刻印实现 | 全部改为 `UC_GlyphBase` 的 C++ 类（构造函数写三级配置与分级参数）；蓝图子类只做表现 / 默认值覆盖；旧 BP 刻印与兼容层已删除 |
| 技能时序 | 数据化时间轴（时刻 + 事件名，`FGlyphTimeline`）+ C++ `HandleTimelineEvent`；蒙太奇只做表现，不驱动逻辑 |
| 三级数值 | `LevelConfigurations`（三级 × 三槽）直取本级，不再乘等级倍率 |
| 输入语义 | 按下沿激活、按住不自动连发；输入窗口（每槽一个、随执行结束关闭）；连段窗口数组 + 延迟冷却 |
| 绑定边界 | 状态层（`AC_BaseCharacter`）承载带数值 / 时长的临时状态、护盾、移速与常驻减伤修饰；AttributeSet 只做持久数值与伤害结算；GAS tag 只做数据 / 事件 / 冷却 / AI 语义 |
| 敌人 AI | 4 种小怪 C++ 状态机；Boss C++ 七标签分层决策器（停用 BP 行为树）；Boss 基础攻击（横扫 / 震地）+ 体型数值 + 蓄势红环 + 环形走位 / 避障 |
| 灰盒表现 | 刻印灰盒表现全部内置 C++（`Glyph/VFX/GreyVfx`）；编辑器只保留 3 个材质；`Glyph.GreyVfx 0/1` 可关闭 |
| 关卡配置 | C++ 平衡表 `C_LayerBalance`（5 层 / 权重池 / 初始池）接管，`bUseCppLayerConfig = true` 覆盖 BP 旧值 |
| 初始池 / 残响 | 默认 4 枚四选一（起手只发 1 枚）；其余 8 枚需对应刻印自身残响 ≥5；终局库存刻印全部转残响（融合主副各 +1） |
| 移速 / 体力 | 玩家 520（BP 600 被覆盖）；Shift 冲刺 ×1.35 + 体力条；小怪 / Boss 移速重排 |
| 信息素归因 | 记录元素 + 刻印 + 放置槽；仅 MobWave 计入；各放置槽按击杀次数加权（每次 +50% 权重）；融合内源记录自身 ID |
| 融合 / 瞬切 | 融合参与槽位走统一路由（多变位来源）；Q 瞬切 = 当前 6 槽 ↔ 预设互换（单套预设，5s 冷却） |
| 配置上下文 | 只留变位可修改的通用字段；刻印独有数值进各自 `LevelParams`；常驻被动改走槽位效果（`ApplySlotEffect`） |
| 文档口径 | 过程性方案 / 计划 / 交接记录并入本 GDD 后删除（2026-12-27） |

### 9.3. 问题修复记录

#### 9.3.1. AbilityTask 激活与清理问题
在开发过程中，C++ 中创建的 AbilityTask 在技能结束后没有被正确清理，导致内存残留和意外回调触发。该问题主要由 AbilityTask 的激活方式引起，具体描述如下：
UGameplayAbility 通过 ActiveTasks 数组管理所有关联的 AbilityTask。当技能结束时，EndAbility 会遍历该数组并清理所有任务。AbilityTask 的正确激活流程分为两步：先将自身注册到 ActiveTasks 数组，再执行内部逻辑。在 C++ 中，ReadyForActivation() 函数封装了这一完整流程，而 Activate() 仅执行内部逻辑，不负责注册。开发初期，在 CreateWaitGameplayEventTask 和 CreatePlayMontageAndWaitTask 等工厂函数中直接调用了 Task->Activate()，而非 ReadyForActivation()。这导致创建的 AbilityTask 虽然内部逻辑正常运行，但未被添加到 ActiveTasks 数组中。当技能结束时，EndAbility 遍历 ActiveTasks 数组找不到该任务，跳过了清理步骤，造成任务残留。正确做法是统一使用 ReadyForActivation() 激活所有 AbilityTask。修正后，EndAbility 能够正常清理所有任务，不再需要额外的 ManagedTasks 数组或手动清理逻辑。

#### 9.3.2. 第一次播放蓄力蒙太奇无动画
在实现蓄力系统时，首次触发蓄力时角色无任何动画表现，蒙太奇未被播放，第二次及之后触发则正常播放。该问题仅在打包后的独立游戏中出现，开发环境中不易复现。
问题根源在于 AbilityTask_PlayMontageAndWait 的内部行为。该任务通过 Montage_Play 播放蒙太奇，但任务的 Activate() 执行并非同步完成，中间存在帧间隔。首次调用时，蒙太奇资源可能尚未完全流送至内存，AbilityTask 激活过程中的异步注册机制与此冲突，导致 Montage_Play 被跳过或返回 0.0f。由于 AbilityTask 不会在失败后自动重试，第一次播放就此失败，动画不显示。后续调用时资源已在内存中，播放正常。解决方案是将蓄力蒙太奇的播放与 AbilityTask 解耦，不再通过 CreatePlayMontageAndWaitTask 播放蓄力动画。蓄力过程由 UGlyphInventoryComponent 独立管理，通过 AnimInstance->Montage_Play() 直接在动画实例上同步播放蒙太奇。此方式绕过了 AbilityTask 的异步注册机制，消除了首次播放时的资源加载时序问题（后续改为数据化时间轴驱动逻辑，蓄力表现改由灰盒 Halo 驱动）。

#### 9.3.3. 2026-12 修复记录摘录

| 问题 | 根因 / 处理 |
|---|---|
| `DistributeTargets` 在单目标多激光 / 多手臂时崩溃 | `Result.Add(Result[Rand])` 自引用触发 TArray 断言 → 先拷贝局部再 Add |
| `AC_GlyphSummonActor::InitSummon` 在 SpawnActorDeferred 阶段 set 血量 ensure | ASC 初始化 / 血量 / 外观挪到 `BeginPlay`；仅嘲讽泥偶有血量与血条 |
| 执行中刻印被「重复获取换新 / 移除」后槽位 Ability 悬挂 | 清槽前先 `InterruptExecution()`，槽位 Ability 正常结束 |
| 沉砾普攻蓄满伤害 ×1.5 不生效 | 蓄力倍率乘错字段（`DamageRate`）；改 `Charge.SpawnActorDamageRate` 并补 `SpawnActorRangeRate` |
| Boss MaxHealth=0 导致 `ApplyHealthScale` 被忽略 | `ApplyInitialAttributes` 在 `BP_BeginInit` 后用 `GE_Init` 兜底 |
| 玩家移速 600（BP 默认）覆盖 C++ 想改的值 | `AC_PlayerCharacter::BeginPlay` 用 `BaseMoveSpeed` 覆盖 `BaseWalkSpeed` |
| 蓄力指示环 / 亮闪写死水色 | `GetChargingGlyph()` + `GreyVfx::GetGlyphColor` 按正在蓄力刻印元素色；分段爆闪取 `ChargeContext.DamageAttribute` |
| Boss 击杀信息素 +1 跨层带入 | `AddPheromoneForKill` 仅 `MobWave` 计入；进入 `LayerStart` 清空残留 |
| 融合刻印主动舍弃残响记错 ID | `ConvertGlyphToResonance` 融合按主源 + 副源各 +1（与结算口径一致） |
| 融合内源 / 变位来源的放置槽归属错误 | `ActivateSlotGlyph` 给所有变位来源写 `GlyphType = 对应变位槽` |
| 小怪血量初始化 / 双血条等 | 小怪 C++ 类统一挂 `C_EnemyHealthBar`；旧 BP 血条组件随旧资产删除 |
| 露珠 L3 技能合体与冷却冲突 | 改用连段机制（`SkillComboWindows = {6}`，见 3.4） |
| 12 枚刻印死写字段 / 重复代码 | 配置上下文收窄 + `LevelParams` 归拢 + 槽位效果 + 公共 helper（见 9.2.12） |

### 9.4. 待确认事项

| 编号 | 事项 | 当前处理 | 需要确认的内容 |
|---|---|---|---|
| O-01 | 词条应用顺序 | 已实现并固定：三级表取本级 → 词条 → 各变位 PreProcessContext → 钳制 →（运行时）蓄力结算后再钳制 | 已确定；新增词条类型沿用此顺序 |
| O-02 | 行为标签逐枚映射 | 12 枚 C++ 构造已写入 GDD 七标签（见 7.2） | 已确定 |
| O-03 | 融合主源选择交互 | 已实现：顿悟界面先选主源，再选同级不同刻印的副源（显示结果预览） | 已确定 |
| O-04 | 变位槽完整表启用时间 | 已实现简化规则：仅第 5 层且大型 / 巨型开放 1 个 AttackVariant | 完整五档表（5~9 / 10~14 / 15~19 / 20+）何时启用 |
| O-05 | 多只 Boss 稍弱规则 | 初版单只 | 多只时的数量、生命倍率、共享信息素规则 |
| O-06 | 融合刻印词条继承 | 已实现：仅继承主源词条，副源词条不保留 | 已确定 |

### 9.5. 已知遗留项

- **编辑器残留（非阻塞，手动清理即可）**：
  1. `BP_C_PlayerCharacter` 的 Components 里仍挂着旧的 `TravelEventComponent`（C++ 类已删除，日志会产生一条 `LogLinker` Warning）；打开蓝图删除该组件即可。
  2. `CountessPlayerCharacter.uasset` 仍引用已删除的 `AM_FireScar_Attack/Move/Skill`（`VerifyImport` Warning，可忽略或清引用）。
  3. `GE_DamageReduction.uasset` 已无引用，可删。
- **敌人 AI 的状态响应未接入**：失明 / 嘲讽 / 隐身目前只施加状态（移速、伤害乘区、免伤、隐身突袭生效），不改变敌人行为（小怪仍按原逻辑追击 / 攻击，Boss 仍照常决策）；嘲讽泥偶不改变敌人目标，只提供实体、血条与范围提示。
- **动作速度未实现**：没有动画 / 蒙太奇系统；原本的 `MontageRate`（动作速度）已从配置上下文删除，轻风 / 岩片的「动作速度」效果只保留移速与伤害 / 范围修正。
- **环境异化**：仅第 5 层 `Dusk` 后处理；随机异象（光源衰减、重力偏移、空间错位）与逐层材质异化为后续扩展。
- **引导未实现**：`bHintsSeen` 只持久化，无内置引导内容。
- **后续扩展**：正式美术、多只 Boss、完整变位槽阶表、6 层以上内容、体系选择 / 第四槽 / 宝物 / 进阶刻印。
