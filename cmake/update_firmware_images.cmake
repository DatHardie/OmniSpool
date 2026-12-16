# Built firmware to firmware/images, all or none
# Inputs: IDS (comma list), FW_DIR, IMAGES_DIR
string(REPLACE "," ";" IDS "${IDS}")
set(_files)
set(_missing)
foreach(_id ${IDS})
    file(GLOB _image ${FW_DIR}/OmniSpool-${_id}.bin ${FW_DIR}/OmniSpool-${_id}.uf2
                     ${FW_DIR}/OmniSpool-${_id}.hex)
    if(_image AND EXISTS ${FW_DIR}/OmniSpool-${_id}.json)
        list(APPEND _files ${_image} ${FW_DIR}/OmniSpool-${_id}.json)
    else()
        list(APPEND _missing ${_id})
    endif()
endforeach()
if(_missing)
    message(FATAL_ERROR "OmniSpool: firmware/images unchanged, not built: ${_missing}")
endif()
file(GLOB _old ${IMAGES_DIR}/OmniSpool-*)
if(_old)
    file(REMOVE ${_old})
endif()
file(COPY ${_files} DESTINATION ${IMAGES_DIR}
     FILE_PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
