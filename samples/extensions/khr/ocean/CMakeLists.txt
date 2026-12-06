# Copyright (c) 2024 Mobica Limited, Marcin Hajder, Piotr Plebański
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

if(OPENCL_SDK_BUILD_OPENGL_SAMPLES)
  add_sample(
      TARGET ocean_gl_ocl_interop
      VERSION 300
      SOURCES opengl/main.cpp opengl/ocean.cpp opengl/ocean.hpp opengl/ocean_util.hpp
      KERNELS twiddle.cl time_spectrum.cl inversion.cl normals.cl fft_kernel.cl init_spectrum.cl
      SHADERS ocean.vert.glsl ocean.frag.glsl ocean.vert.spv ocean.frag.spv
      LIBS glm::glm)
endif()

if(OPENCL_SDK_BUILD_VULKAN_SAMPLES)
  add_sample(
      TARGET ocean_vk_ocl_interop
      VERSION 300
      SOURCES vulkan/main.cpp vulkan/ocean.cpp vulkan/ocean.hpp vulkan/ocean_util.hpp
      KERNELS twiddle.cl time_spectrum.cl inversion.cl normals.cl fft_kernel.cl init_spectrum.cl
      SHADERS ocean.vert.glsl ocean.frag.glsl ocean.vert.spv ocean.frag.spv
      LIBS Vulkan::Vulkan glm::glm
      DEFINITIONS
          $<$<PLATFORM_ID:Windows>:NOMINMAX>
          $<$<PLATFORM_ID:Windows>:WIN32_LEAN_AND_MEAN>)
endif()
