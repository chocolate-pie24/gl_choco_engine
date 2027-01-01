<!-- SPDX-License-Identifier: MIT -->
# GLCE Sample Robot v5 — Independent Base Motor Mount

## Overview

Sample Robot v5 is an untextured articulated robot asset used by the GLCE Sample Robot Scene to demonstrate hierarchical model transforms, independent model instances, and shared geometry and material resources.

The scene loads the model directly from the GLCE asset files through the Engine's Untextured Model API. The original ASCII STL files are retained as source geometry; the runtime uses converted GLCE geometry files instead.

## Mechanical design

v5 introduces a separate `base_motor_mount` to connect the base motor output shaft to the rotating shoulder support. This addresses the v4 visual collision in which the upright structural riser penetrated the base motor housing.

The same unchanged motor geometry is reused for all four motors. Rather than moving the motor or changing the joint centers, v5 separates the fixed foundation from the rotating mount.

```text
Model root
  ├── base_support       fixed foundation below the motor
  ├── motor              fixed base motor housing (+Z output shaft)
  └── Base Yaw
       └── base_motor_mount
            hub above the motor + offset riser + shoulder shelf
```

The mount is a conceptual coupling bracket, not a production motor-mount specification. Its hub begins at Z = +23.5 mm, at the top of the motor output shaft. The foundation terminates at Z = −15.5 mm, touching the motor's bottom rear cap rather than intersecting its housing.

All model dimensions and translations are expressed in millimeters; rotations are expressed in degrees.

## Asset directory structure

The runtime assets are organized under `assets/sample_robot_scene/`:

```text
sample_robot_scene/
├── geometries/
│   ├── assembly_preview.png
│   ├── README.md
│   ├── *.ugeo              (10 untextured geometry files)
│   └── old/
│       └── *.stl           (10 original ASCII STL files)
├── materials/
│   ├── actuator_mat.phong_mat
│   ├── end_tool_mat.phong_mat
│   └── link_mat.phong_mat
├── meshes/
│   └── *.umesh             (10 untextured mesh configurations)
└── models/
    └── robot_sample.umesh_model
```

The runtime dependency chain is:

```text
robot_sample.umesh_model
    ├── coordinate definitions (names, IDs, parents, local transforms)
    └── mesh bindings (coordinate ID + mesh asset reference)
            └── *.umesh
                 ├── *.ugeo
                 └── *.phong_mat
```

- `.umesh_model` defines the model's coordinate hierarchy and mesh bindings.
- `.umesh` references a geometry and a Phong material.
- `.ugeo` contains the converted untextured geometry.
- `.phong_mat` defines the material used for rendering.

Asset subdirectories are relative to the asset root (`assets/`), and resource names omit their file extensions.

The original STL geometry can be converted using the project's `tools/stl_converter/convert.py`. See [the STL converter README](../../../tools/stl_converter/README.md) for its usage and output format. The original STL files are not required at runtime.

## Kinematic coordinate tree

The v5 design has the following hierarchy. The numeric IDs below describe the original v5 coordinate layout; the runtime asset is the authoritative definition.

```text
Model Root [0] (implicit)
  ├── Fixed Foundation [13]       → base_support
  ├── Fixed Base Motor [9]        → motor
  └── Base Yaw [1]                → base_motor_mount
       ├── Shoulder Motor [10]   → motor (axis +Y)
       └── Shoulder Pitch [2]     → shoulder_link
            ├── Elbow Motor [11]  → motor (axis +Y)
            └── Elbow Pitch [3]   → elbow_link
                 ├── Wrist Motor [12] → motor (axis +X)
                 └── Wrist Roll [4]   → wrist_link, tool_interface
                      └── Tool Mount [8] → gripper_body
                           ├── Left Finger [5]  → left_finger
                           ├── Right Finger [6] → right_finger
                           └── TCP [7]          → no mesh
```

The foundation and base motor are fixed relative to the model root, not to the Base Yaw coordinate. The mount and its descendants rotate with Base Yaw.

The original v5 joint offsets are preserved in the design: shoulder (0, 0, 140), elbow (150, 0, 0), wrist (120, 0, 0), and tool mount (26, 0, 0) relative to the wrist.

Coordinate ID 0 is created implicitly by the Engine and is used by the scene to position and orient each entire robot. A coordinate may have multiple mesh bindings (e.g. the wrist) or no mesh binding (e.g. TCP).

### Coordinate names

The Sample Robot Scene resolves the following coordinate names from the model description returned by `untextured_model_create()`:

- `base_yaw`
- `shoulder_pitch`
- `elbow_pitch`
- `wrist_roll`
- `left_finger`
- `right_finger`
- `tcp`

These names must be present and unique among the coordinates used by the scene. The scene stores the resolved coordinate IDs rather than hard-coding the joint IDs in its animation logic.

## Geometry and material reuse

The v5 design consists of 13 mesh bindings per robot, referencing 10 unique mesh/geometry resources and three shared Phong materials.

| Mesh resource | Bindings per robot | Material |
|---|---:|---|
| `base_support` | 1 | `link_mat` |
| `base_motor_mount` | 1 | `link_mat` |
| `motor` | 4 | `actuator_mat` |
| `shoulder_link` | 1 | `link_mat` |
| `elbow_link` | 1 | `link_mat` |
| `wrist_link` | 1 | `link_mat` |
| `tool_interface` | 1 | `actuator_mat` |
| `gripper_body` | 1 | `end_tool_mat` |
| `left_finger` | 1 | `end_tool_mat` |
| `right_finger` | 1 | `end_tool_mat` |

The four motor bindings reference the same `motor.umesh` asset. Geometry and material resources can therefore be shared through their respective registries, while each mesh binding is transformed by its own coordinate.

## GLCE integration

The Sample Robot Scene creates two independent Untextured Model instances from the same model asset:

- Model subdirectory: `sample_robot_scene/models`
- Model resource name: `robot_sample`
- Model file: [`robot_sample.umesh_model`](../models/robot_sample.umesh_model)

The Engine loads the model configuration, imports the referenced mesh resources, and constructs a Transform Tree and a Mesh Map for each instance. Each instance has independent coordinate transforms, but the underlying geometry and material resources can be shared.

The scene places the two robots at different root translations and applies a 270-degree X-axis root rotation to align the model's local +Z up direction with the scene's +Y up direction.

The current animation demonstrates independent transforms:

| Robot 1 | Robot 2 |
|---|---|
| Continuous base yaw | Continuous wrist roll |
| Oscillating shoulder pitch | Oscillating elbow pitch |
| | Symmetric gripper opening and closing |

The scene also creates red debug AABB line meshes for the robot meshes at runtime and renders them alongside the models. The floor grid is generated at runtime and is not part of the robot asset.

The model configuration is now loaded directly by the Engine. The former `.glce_model` example and the C dummy loader are no longer required for this scene.

## Changes from v4

| Property | v4 | v5 |
|---|---|---|
| Shared motor geometry | One geometry reused four times | Unchanged |
| Fixed base geometry | Footing and riser intersect motor | Footing only |
| Rotating structural support | Part of base support | Separate `base_motor_mount` |
| Joint positions | Original layout | Unchanged |
| Base motor and foundation | Rotate with base yaw | Fixed relative to model root |
| Unique source geometries | 9 | 10 |
| Mesh bindings per robot | 12 | 13 |

Only the foundation and new motor mount geometry changed during the original v4-to-v5 geometry revision. The other eight source STLs were retained.

## Verification scope

The original v5 STL package was checked for ASCII STL format, watertightness, single-component topology, consistent winding, and positive signed volume.

These checks do not establish collision-free motion, shaft fit or tolerances, screw-hole alignment, or real-world mechanical functionality. The separation of the base motor and rotating structure addresses the specific v4 penetration in the zero pose.

This asset is intended for visual and educational use in GLCE, not for manufacturing.
