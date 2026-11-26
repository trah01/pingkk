# Use the manifest shipped with the selected Qt kit so its startup metadata
# and deployment placeholders stay in sync with androiddeployqt.
set(package_dir "${CMAKE_CURRENT_BINARY_DIR}/android-package")
get_filename_component(qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
set(template "${qt_prefix}/src/android/templates/AndroidManifest.xml")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${template}")
file(READ "${template}" manifest)
string(REGEX REPLACE "android:extractNativeLibs=\"[^\"]*\"" "" manifest "${manifest}")
string(REGEX REPLACE "android:icon=\"[^\"]*\"" "" manifest "${manifest}")
string(REPLACE "<application" "<application android:extractNativeLibs=\"true\" android:icon=\"@drawable/pingkk_icon\"" manifest "${manifest}")
file(MAKE_DIRECTORY "${package_dir}/res/drawable-nodpi")
file(WRITE "${package_dir}/AndroidManifest.xml" "${manifest}")
set(gradle_template "${qt_prefix}/src/android/templates/build.gradle")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${gradle_template}")
file(READ "${gradle_template}" gradle)
file(WRITE "${package_dir}/build.gradle" "${gradle}
android.packagingOptions.jniLibs.useLegacyPackaging = true
")
configure_file(assets/pingkk-icon-rounded.png "${package_dir}/res/drawable-nodpi/pingkk_icon.png" COPYONLY)
set(java_path "src/cn/trah/pingkk/NetworkInfo.java")
configure_file("packaging/android/${java_path}" "${package_dir}/${java_path}" COPYONLY)

# Android installs executable payloads only from the APK's native library directory.
set_target_properties(pingkk PROPERTIES
    OUTPUT_NAME libpingkk_cli.so
    RUNTIME_OUTPUT_DIRECTORY "${package_dir}/libs/${ANDROID_ABI}")
math(EXPR android_version_code "${PROJECT_VERSION_MAJOR} * 1000000 + ${PROJECT_VERSION_MINOR} * 1000 + ${PROJECT_VERSION_PATCH}")
set_target_properties(pingkk_gui PROPERTIES
    QT_ANDROID_PACKAGE_SOURCE_DIR "${package_dir}"
    QT_ANDROID_PACKAGE_NAME cn.trah.pingkk
    QT_ANDROID_APP_NAME pingkk
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE "${android_version_code}")
set_property(TARGET pingkk_gui APPEND PROPERTY QT_ANDROID_PERMISSIONS
    android.permission.INTERNET android.permission.ACCESS_NETWORK_STATE)
