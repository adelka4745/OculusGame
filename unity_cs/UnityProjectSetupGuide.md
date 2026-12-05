# 🚀 Руководство по запускy Gorilla Tag & Scary Baboon 3D VR в Unity под Meta Quest

Все C# скрипты полностью подготовлены для создания **100% полноценного 3D Standalone VR приложения** на C# в Unity Engine.

---

## 📁 Созданные C# Модули (`unity_cs/`)

1. **`GorillaTagLocomotion.cs`**:
   * Физика отталкивания руками (`Physics.OverlapSphere`).
   * Векторы скоростей кистей рук.
   * Виброотклик контроллеров Meta Quest.

2. **`ScaryBaboonMonsterAI.cs`**:
   * ИИ монстров **Дейзи (Daisy)**, **Киккера (Kikker)**, **Пико (Pico)** и **Боба (Bob)** на `NavMeshAgent`.
   * Замирание Пико под прямым взглядом игрока.

3. **`HorrorRublesShop.cs`**:
   * Пассивный заработок **Horror Rubles** (+25 HR каждые 3с).
   * Покупка масок, скинов и ауры.

4. **`VRHandAnimator.cs`**:
   * Анимация 3D кистей рук обезьянки при нажатии курков (Grip / Trigger).

5. **`JumpscareManager.cs`**:
   * Воспроизведение звука крика в 3D VR наушниках.
   * Вспышка красного экрана в глазах.
   * Превращение игрока в Лавовую Обезьяну (`Lava Monkey Material`).

6. **`WorldHUD3D.cs`**:
   * 3D Наручный HUD (3D Wrist Canvas) на запястье обезьяны в VR пространстве.

---

## 🛠 Пошаговая инструкция по сборке 3D VR APK в Unity

### Шаг 1: Создание проекта в Unity
1. Откройте **Unity Hub** $\rightarrow$ Создайте новый проект с шаблоном **3D (URP)** или **VR (URP)**.
2. Откройте **Window** $\rightarrow$ **Package Manager** $\rightarrow$ Установите пакет **OpenXR Plugin** и **Meta XR Core SDK**.

### Шаг 2: Перенос C# Скриптов
1. Скопируйте всю папку `unity_cs/` в окно `Assets/` вашего проекта Unity.

### Шаг 3: Настройка Игровой Сцены 3D VR
1. Добавьте объект **XR Origin (VR Rig)** для головы и контроллеров Meta Quest.
2. Навесьте `GorillaTagLocomotion.cs` на `XR Origin`.
3. Создайте 3D Лабиринт/Карту и запеките навигационную сетку (**Window -> AI -> Navigation -> Bake**).
4. Добавьте 3D модели монстров и навесьте скрипт `ScaryBaboonMonsterAI.cs`.

### Шаг 4: Настройка сборки под Meta Quest
1. Перейдите в **File -> Build Settings** $\rightarrow$ Выберите платформу **Android** $\rightarrow$ Нажмите **Switch Platform**.
2. В **Player Settings -> XR Plugin Management** включите галочку **OpenXR** и отметьте профиль **Meta Quest Support**.
3. Нажмите **Build and Run**! Unity скомпилирует C# код через IL2CPP и запустит Полноценную 3D VR Игру на вашей гарнитуре Meta Quest.
