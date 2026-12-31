# SPDX-License-Identifier: Apache-2.0
add_executable(test_v2_multi_instance
    test_v2_multi_instance.c
)
target_link_libraries(test_v2_multi_instance PRIVATE fl::core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v2_multi_instance PRIVATE m)
endif()
add_test(NAME test_v2_multi_instance COMMAND test_v2_multi_instance)

add_executable(test_spsc_tsan
    test_spsc_tsan.c
)
target_link_libraries(test_spsc_tsan PRIVATE fl::core fl::hal fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_spsc_tsan PRIVATE m)
endif()
add_test(NAME test_spsc_tsan COMMAND test_spsc_tsan)

add_executable(test_simd_parity
    test_simd_parity.c
    test_simd_scalar_ref.c
)
set_source_files_properties(test_simd_scalar_ref.c PROPERTIES
    COMPILE_DEFINITIONS FL_SIMD_FORCE_SCALAR=1
)
target_link_libraries(test_simd_parity PRIVATE fl::simd fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_simd_parity PRIVATE m)
endif()
add_test(NAME test_simd_parity COMMAND test_simd_parity)

add_executable(test_tlv_fuzz
    test_tlv_fuzz.c
)
target_link_libraries(test_tlv_fuzz PRIVATE fl::core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_tlv_fuzz PRIVATE m)
endif()
add_test(NAME test_tlv_fuzz COMMAND test_tlv_fuzz)
