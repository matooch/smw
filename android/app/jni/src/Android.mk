# The game, as libmain.so: the same sources as the Makefile, plus the touch controls.
LOCAL_PATH := $(call my-dir)
ROOT := $(LOCAL_PATH)/../../../..

include $(CLEAR_VARS)
LOCAL_MODULE := main
LOCAL_C_INCLUDES := $(ROOT) $(ROOT)/src $(LOCAL_PATH)/../../../SDL/include
LOCAL_SRC_FILES := $(wildcard $(ROOT)/smb1/*.c $(ROOT)/smbll/*.c $(ROOT)/src/*.c $(ROOT)/src/snes/*.c) \
  $(ROOT)/third_party/gl_core/gl_core_3_1.c $(ROOT)/src/platform/touch/touch_controls.c
LOCAL_CFLAGS := -O2 -fno-strict-aliasing -DSYSTEM_VOLUME_MIXER_AVAILABLE=0 -Wno-everything
LOCAL_SHARED_LIBRARIES := SDL2
LOCAL_LDLIBS := -lGLESv1_CM -lGLESv2 -lOpenSLES -llog -landroid
include $(BUILD_SHARED_LIBRARY)
