if(NOT DEFINED BUNDLE_DIR OR NOT DEFINED TARGET_EXE OR NOT DEFINED LIBUSB_DYLIB)
    message(FATAL_ERROR "BundleMacOsLibusb.cmake requires BUNDLE_DIR, TARGET_EXE, and LIBUSB_DYLIB")
endif()

file(REAL_PATH "${LIBUSB_DYLIB}" LIBUSB_REAL)
set(FRAMEWORKS_DIR "${BUNDLE_DIR}/Contents/Frameworks")
set(DEST_DYLIB "${FRAMEWORKS_DIR}/libusb-1.0.0.dylib")

file(MAKE_DIRECTORY "${FRAMEWORKS_DIR}")
file(COPY_FILE "${LIBUSB_REAL}" "${DEST_DYLIB}")
execute_process(COMMAND chmod 755 "${DEST_DYLIB}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND install_name_tool -id "@rpath/libusb-1.0.0.dylib" "${DEST_DYLIB}" COMMAND_ERROR_IS_FATAL ANY)

execute_process(
    COMMAND otool -L "${TARGET_EXE}"
    OUTPUT_VARIABLE OTOOL_OUT
    COMMAND_ERROR_IS_FATAL ANY
)
string(REGEX MATCH "[^\t\r\n ]*libusb-1\\.0[^\t\r\n ]*" OLD_LIBUSB_REF "${OTOOL_OUT}")
if(OLD_LIBUSB_REF AND NOT OLD_LIBUSB_REF STREQUAL "@rpath/libusb-1.0.0.dylib")
    execute_process(
        COMMAND install_name_tool -change "${OLD_LIBUSB_REF}" "@rpath/libusb-1.0.0.dylib" "${TARGET_EXE}"
        COMMAND_ERROR_IS_FATAL ANY
    )
endif()

execute_process(COMMAND codesign --force --sign - "${DEST_DYLIB}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND codesign --force --sign - "${BUNDLE_DIR}" COMMAND_ERROR_IS_FATAL ANY)
