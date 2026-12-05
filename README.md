# guikit/diagram

Interactive BPMN 2.0 Diagram Modeler & Live Token Simulator (`BpmnEditor`) for **[GuiKit](https://github.com/guikit/guikit)**.

## SAST Tools

[![PVS-Studio](https://img.shields.io/badge/PVS--Studio-SAST%20Verified-01a8e5?style=for-the-badge)](https://pvs-studio.com/pvs-studio/?utm_source=website&utm_medium=github&utm_campaign=open_source)

[PVS-Studio](https://pvs-studio.com/pvs-studio/?utm_source=website&utm_medium=github&utm_campaign=open_source) - static code analyzer for Enterprise (C, C++, C#, Go, and Java) and Web (JS and TS) development.

## Screenshots

![BPMN 2.0 Modeler & Token Simulator](docs/screenshots/bpmn_modeler.png)

## Highlights

- **Full BPMN 2.0 Modeling (`bpmn-js` parity)**: Start/Intermediate/End events, User/Service/Script/Manual tasks, Exclusive/Parallel/Inclusive gateways, pools & swimlanes, annotations, and sequence/message flows.
- **Interactive Authoring**: Left creation palette, floating context pad, orthogonal Manhattan waypoint routing, marquee multi-selection, undo/redo history, and inline label editing.
- **Live Token Simulation**: Step through or run animated process tokens directly inside the diagram canvas with gateway branching and completion tracking.

## Quick Usage

```cpp
#include "guikit/guikit.hpp"
#include "guikit/diagram.hpp"

guikit::diagram::BpmnEditor(ui, bpmnModel, {.height = guikit::SizeMode::Stretch});
```

## CMake Integration

```cmake
add_subdirectory(guikit)
add_subdirectory(diagram)

target_link_libraries(my_app PRIVATE guikit::guikit guikit::diagram)
```

For the unified workspace and full **GuiKit Showroom** interactive showcase (`guikit_showroom`), see **[`guikit/bundle`](https://github.com/guikit/bundle)**.

## License

BSD Zero Clause License (`0BSD`). See [LICENSE](LICENSE) for details.
