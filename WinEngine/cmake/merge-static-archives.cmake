if(NOT DEFINED ARCHIVER OR NOT DEFINED OUTPUT_ARCHIVE OR NOT DEFINED INPUT_ARCHIVES)
    message(FATAL_ERROR "ARCHIVER, OUTPUT_ARCHIVE, and INPUT_ARCHIVES are required")
endif()

foreach(archive IN LISTS INPUT_ARCHIVES)
    if(NOT EXISTS "${archive}")
        message(FATAL_ERROR "Static dependency archive not found: ${archive}")
    endif()
endforeach()

get_filename_component(output_directory "${OUTPUT_ARCHIVE}" DIRECTORY)
file(MAKE_DIRECTORY "${output_directory}")
file(REMOVE "${OUTPUT_ARCHIVE}")

set(mri_file "${OUTPUT_ARCHIVE}.mri")
set(mri_content "CREATE ${OUTPUT_ARCHIVE}\n")
foreach(archive IN LISTS INPUT_ARCHIVES)
    string(APPEND mri_content "ADDLIB ${archive}\n")
endforeach()
string(APPEND mri_content "SAVE\nEND\n")
file(WRITE "${mri_file}" "${mri_content}")

execute_process(
    COMMAND "${ARCHIVER}" -M
    INPUT_FILE "${mri_file}"
    RESULT_VARIABLE merge_result
    OUTPUT_VARIABLE merge_output
    ERROR_VARIABLE merge_error)
file(REMOVE "${mri_file}")

if(NOT merge_result EQUAL 0)
    message(FATAL_ERROR "Failed to merge static archives:\n${merge_output}${merge_error}")
endif()

execute_process(
    COMMAND "${ARCHIVER}" s "${OUTPUT_ARCHIVE}"
    RESULT_VARIABLE index_result
    OUTPUT_VARIABLE index_output
    ERROR_VARIABLE index_error)

if(NOT index_result EQUAL 0)
    message(FATAL_ERROR "Failed to index merged archive:\n${index_output}${index_error}")
endif()
