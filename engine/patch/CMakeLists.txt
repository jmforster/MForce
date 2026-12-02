mforce_module(patch JSON
  SOURCES src/build_graph.cpp
          src/edit.cpp
          src/edit_faces.cpp
          src/edit_fragments.cpp
          src/edit_groups.cpp
          src/edit_nodes.cpp
          src/edit_replace.cpp
          src/edit_shapes.cpp
          src/edit_support.cpp
          src/edit_wires.cpp
          src/fragment_text.cpp
          src/node_fill.cpp
          src/node_json.cpp
          src/patch.cpp
          src/patch_json.cpp
          src/preview.cpp
          src/retired_spellings.cpp
          src/table_rule.cpp
          src/type_declarations.cpp
  USES    core source)

mforce_tests(patch
  SOURCES tests/main.cpp
          tests/blep_tests.cpp
          tests/codec_refusal_tests.cpp
          tests/codec_tests.cpp
          tests/edit_census_tests.cpp
          tests/edit_tests.cpp
          tests/structural_edit_tests.cpp
          tests/face_edit_tests.cpp
          tests/group_edit_tests.cpp
          tests/fragment_edit_tests.cpp
          tests/replace_edit_tests.cpp
          tests/edit_proof_tests.cpp
          tests/shape_edit_tests.cpp
          tests/preview_tests.cpp
          tests/envelope_form_tests.cpp
          tests/graph_build_tests.cpp
          tests/patch_check_tests.cpp
          tests/patch_record_tests.cpp
          tests/preset_curve_label_tests.cpp
          tests/registry_setup.cpp
          tests/retired_spelling_tests.cpp
          tests/type_declaration_tests.cpp)
