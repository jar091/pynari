// ======================================================================== //
// Copyright 2024-2026 Ingo Wald                                            //
//                                                                          //
// Licensed under the Apache License, Version 2.0 (the "License");          //
// you may not use this file except in compliance with the License.         //
// You may obtain a copy of the License at                                  //
//                                                                          //
//     http://www.apache.org/licenses/LICENSE-2.0                           //
//                                                                          //
// Unless required by applicable law or agreed to in writing, software      //
// distributed under the License is distributed on an "AS IS" BASIS,        //
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. //
// See the License for the specific language governing permissions and      //
// limitations under the License.                                           //
// ======================================================================== //

#define PYBIND11_DETAILED_ERROR_MESSAGES 1
#include "pynari/Context.h"
#include "pynari/World.h"
#include "pynari/Frame.h"
#include "pynari/Instance.h"
#include "pynari/Camera.h"
#include "pynari/Renderer.h"
#include "pynari/Surface.h"
#include "pynari/Material.h"
#include "pynari/Light.h"
#include "pynari/Sampler.h"
#include "pynari/Geometry.h"
#include "pynari/Group.h"
#include "pynari/Array.h"
#include "pynari/SpatialField.h"
#include "pynari/Volume.h"

PYBIND11_DECLARE_HOLDER_TYPE(T, std::shared_ptr<T>);

using namespace pynari;

namespace pynari {
  bool has_cuda_capable_gpu();
}

PYBIND11_MODULE(pynari, m) {
  // optional module docstring
  m.doc() = "barney python wrappers";

  // create one context; almost all functions are then per context
  m.def("newDevice", &createContext,
        "Creates an barney Context object",
        py::arg("libName"),
        py::arg("devName")="default");
 
  m.attr("DATA_TYPE")     = py::int_((int)ANARI_DATA_TYPE);
  m.attr("STRING")        = py::int_((int)ANARI_STRING);
  m.attr("BOOL")          = py::int_((int)ANARI_BOOL);
  m.attr("OBJECT")        = py::int_((int)ANARI_OBJECT);
  m.attr("SURFACE")       = py::int_((int)ANARI_SURFACE);
  m.attr("GEOMETRY")      = py::int_((int)ANARI_GEOMETRY);
  m.attr("MATERIAL")      = py::int_((int)ANARI_MATERIAL);
  m.attr("LIGHT")         = py::int_((int)ANARI_LIGHT);
  m.attr("SAMPLER")       = py::int_((int)ANARI_SAMPLER);
  m.attr("RENDERER")      = py::int_((int)ANARI_RENDERER);
  m.attr("CAMERA")        = py::int_((int)ANARI_CAMERA);
  m.attr("WORLD")         = py::int_((int)ANARI_WORLD);
  m.attr("SPATIAL_FIELD") = py::int_((int)ANARI_SPATIAL_FIELD);
  m.attr("VOLUME")        = py::int_((int)ANARI_VOLUME);
  m.attr("GROUP")         = py::int_((int)ANARI_GROUP);
  m.attr("INSTANCE")      = py::int_((int)ANARI_INSTANCE);  
  
  m.attr("ARRAY")         = py::int_((int)ANARI_ARRAY);
  m.attr("ARRAY1D")       = py::int_((int)ANARI_ARRAY1D);
  m.attr("ARRAY2D")       = py::int_((int)ANARI_ARRAY2D);
  m.attr("ARRAY3D")       = py::int_((int)ANARI_ARRAY3D);

  m.attr("FLOAT32")       = py::int_((int)ANARI_FLOAT32);
  m.attr("FLOAT32_VEC2")  = py::int_((int)ANARI_FLOAT32_VEC2);
  m.attr("FLOAT32_VEC3")  = py::int_((int)ANARI_FLOAT32_VEC3);
  m.attr("FLOAT32_VEC4")  = py::int_((int)ANARI_FLOAT32_VEC4);

  m.attr("FLOAT32_MAT3x4")= py::int_((int)ANARI_FLOAT32_MAT3x4);
  m.attr("FLOAT32_MAT4X4")= py::int_((int)ANARI_FLOAT32_MAT4);
  m.attr("FLOAT32_MAT4")  = py::int_((int)ANARI_FLOAT32_MAT4);
  
  m.attr("UINT32")        = py::int_((int)ANARI_UINT32);
  m.attr("UINT32_VEC2")   = py::int_((int)ANARI_UINT32_VEC2);
  m.attr("UINT32_VEC3")   = py::int_((int)ANARI_UINT32_VEC3);
  m.attr("UINT32_VEC4")   = py::int_((int)ANARI_UINT32_VEC4);

  m.attr("INT32")         = py::int_((int)ANARI_INT32);
  m.attr("INT32_VEC2")    = py::int_((int)ANARI_INT32_VEC2);
  m.attr("INT32_VEC3")    = py::int_((int)ANARI_INT32_VEC3);
  m.attr("INT32_VEC4")    = py::int_((int)ANARI_INT32_VEC4);

  m.attr("UINT64")        = py::int_((int)ANARI_UINT64);
  m.attr("INT64")         = py::int_((int)ANARI_INT64);
  
  m.attr("UFIXED8_VEC4")  = py::int_((int)ANARI_UFIXED8_VEC4);
  m.attr("UFIXED8_RGBA_SRGB")  = py::int_((int)ANARI_UFIXED8_RGBA_SRGB);
  m.attr("UFIXED8")       = py::int_((int)ANARI_UFIXED8);
  m.attr("UFIXED8_VEC2")  = py::int_((int)ANARI_UFIXED8_VEC2);
  m.attr("UFIXED8_VEC3")  = py::int_((int)ANARI_UFIXED8_VEC3);
  m.attr("UFIXED8_RGB_SRGB")  = py::int_((int)ANARI_UFIXED8_RGB_SRGB);
  m.attr("FIXED16_VEC2")  = py::int_((int)ANARI_FIXED16_VEC2);
  m.attr("FIXED16_VEC3")  = py::int_((int)ANARI_FIXED16_VEC3);
  m.attr("FLOAT32_MAT3")  = py::int_((int)ANARI_FLOAT32_MAT3);
  m.attr("FRAME")         = py::int_((int)ANARI_FRAME);

  // iw - not anari spelling, but ...
  m.attr("FLOAT")  = py::int_((int)ANARI_FLOAT32);
  m.attr("float")  = py::int_((int)ANARI_FLOAT32);
  m.attr("float2") = py::int_((int)ANARI_FLOAT32_VEC2);
  m.attr("float3") = py::int_((int)ANARI_FLOAT32_VEC3);
  m.attr("float4") = py::int_((int)ANARI_FLOAT32_VEC4);

  m.attr("UINT")   = py::int_((int)ANARI_UINT32);
  m.attr("uint")   = py::int_((int)ANARI_UINT32);
  m.attr("uint2")  = py::int_((int)ANARI_UINT32_VEC2);
  m.attr("uint3")  = py::int_((int)ANARI_UINT32_VEC3);
  m.attr("uint4")  = py::int_((int)ANARI_UINT32_VEC4);

  m.attr("UINT8")        = py::int_((int)ANARI_UINT8);
  m.attr("UINT8_VEC2")   = py::int_((int)ANARI_UINT8_VEC2);
  m.attr("UINT8_VEC3")   = py::int_((int)ANARI_UINT8_VEC3);
  m.attr("UINT8_VEC4")   = py::int_((int)ANARI_UINT8_VEC4);

  m.attr("FLOAT32_BOX1") = py::int_((int)ANARI_FLOAT32_BOX1);
  m.attr("FLOAT32_BOX2") = py::int_((int)ANARI_FLOAT32_BOX2);
  m.attr("FLOAT32_BOX3") = py::int_((int)ANARI_FLOAT32_BOX3);
  m.attr("FLOAT32_BOX4") = py::int_((int)ANARI_FLOAT32_BOX4);
  m.attr("FLOAT32_RANGE1") = py::int_((int)ANARI_FLOAT32_BOX1);
  m.attr("FLOAT32_RANGE2") = py::int_((int)ANARI_FLOAT32_BOX2);
  m.attr("FLOAT32_RANGE3") = py::int_((int)ANARI_FLOAT32_BOX3);
  m.attr("FLOAT32_RANGE4") = py::int_((int)ANARI_FLOAT32_BOX4);
  
  
  // -------------------------------------------------------
  auto object
    = py::class_<pynari::Object,
                 std::shared_ptr<pynari::Object>>(m, "anari::Object");
  /*! set FROM a python pynari object */
  object.def("setParameter",  &pynari::Object::set_object);
  object.def("setAndReleaseParameter",  &pynari::Object::set_and_release_object);
  object.def("setParameter",  &pynari::Object::set_object_notype);
  object.def("setAndReleaseParameter",  &pynari::Object::set_and_release_object_notype);
  /*! set FROM a python string */
  object.def("setParameter",  &pynari::Object::set_string);
  object.def("setParameter",  &pynari::Object::set_string_notype);
  object.def("setParameterArray",    &pynari::Object::setArray_list);
  object.def("setParameterArray1D",  &pynari::Object::setArray1D_list);
  // object.def("setParameterArray2D",  &pynari::Object::setArray2D_list);
  // object.def("setParameterArray3D",  &pynari::Object::setArray3D_list);
  object.def("setParameterArray",    &pynari::Object::setArray_np);
  object.def("setParameterArray1D",  &pynari::Object::setArray1D_np);
  object.def("setParameterArray2D",  &pynari::Object::setArray2D_np);
  object.def("setParameterArray3D",  &pynari::Object::setArray3D_np);
  /*! set FROM a python int value.

    These MUST be registered before the float overloads below: pybind11
    tries overloads in registration order, and its float caster accepts a
    python int even in the first (no-conversion) pass. With the float
    overloads first, setParameter('size',uint2,[w,h]) and
    setParameter('pixelSamples',INT32,n) reach set_float2/set_float, which
    throw "unsupported type ANARI_UINT32_VEC2 / ANARI_INT32". Registering
    the integer overloads first sends python ints to them, while python
    floats still reach the float overloads (they are rejected by the
    integer casters in the first pass). */
  object.def("setParameter",  &pynari::Object::set_ulong);

  object.def("setParameter",  &pynari::Object::set_uint);
  object.def("setParameter",  &pynari::Object::set_uint2);
  object.def("setParameter",  &pynari::Object::set_uint3);
  object.def("setParameter",  &pynari::Object::set_uint4);
  object.def("setParameter",  &pynari::Object::set_uint_vec);

  /*! set FROM a python float value */
  object.def("setParameter",  &pynari::Object::set_float);
  /*! set FROM a python float tuple */
  object.def("setParameter",  &pynari::Object::set_float2);
  object.def("setParameter",  &pynari::Object::set_float3);
  object.def("setParameter",  &pynari::Object::set_float4);
  object.def("setParameter",  &pynari::Object::set_float12);
  object.def("setParameter",  &pynari::Object::set_float16);
  object.def("setParameter",  &pynari::Object::set_float_vec);

  object.def("setParameterRaw", &pynari::Object::set_raw,
             "sets a parameter of any numerical type from the memory of a buffer",
             py::arg("name"), py::arg("type"), py::arg("buffer"));
  object.def("unsetParameter", &pynari::Object::unset);
  object.def("unsetAllParameters", &pynari::Object::unsetAll);
  object.def("getProperty", &pynari::Object::getProperty,
             "value of a property, None if the object does not have it",
             py::arg("name"), py::arg("type"), py::arg("wait")=true);
  object.def("commitParameters", &pynari::Object::commit);
  object.def("release", &pynari::Object::releaseFromApp);
  // -------------------------------------------------------
  auto camera
    = py::class_<pynari::Camera,pynari::Object,
                 std::shared_ptr<pynari::Camera>>(m, "anari::Camera");
  // -------------------------------------------------------
  auto renderer
    = py::class_<pynari::Renderer,pynari::Object,
                 std::shared_ptr<pynari::Renderer>>(m, "anari::Renderer");
  // -------------------------------------------------------
  auto surface
    = py::class_<pynari::Surface,pynari::Object,
                 std::shared_ptr<pynari::Surface>>(m, "anari::Surface");
  // -------------------------------------------------------
  auto spatialField
    = py::class_<pynari::SpatialField,pynari::Object,
                 std::shared_ptr<pynari::SpatialField>>(m, "anari::SpatialField");
  // -------------------------------------------------------
  auto volume
    = py::class_<pynari::Volume,pynari::Object,
                 std::shared_ptr<pynari::Volume>>(m, "anari::Volume");
  // -------------------------------------------------------
  auto material
    = py::class_<pynari::Material,pynari::Object,
                 std::shared_ptr<pynari::Material>>(m, "anari::Material");
  // -------------------------------------------------------
  auto light
    = py::class_<pynari::Light,pynari::Object,
                 std::shared_ptr<pynari::Light>>(m, "anari::Light");
  // -------------------------------------------------------
  auto sampler
    = py::class_<pynari::Sampler,pynari::Object,
                 std::shared_ptr<pynari::Sampler>>(m, "anari::Sampler");
  // -------------------------------------------------------
  auto geometry
    = py::class_<pynari::Geometry,pynari::Object,
                 std::shared_ptr<pynari::Geometry>>(m, "anari::Geometry");
  // -------------------------------------------------------
  auto world
    = py::class_<pynari::World,pynari::Object,
                 std::shared_ptr<pynari::World>>(m, "anari::World");

  world.def("getBounds", &pynari::World::getBounds);
  
  // -------------------------------------------------------
  auto group
    = py::class_<pynari::Group,pynari::Object,
                 std::shared_ptr<pynari::Group>>(m, "anari::Group");
  // -------------------------------------------------------
  auto instance
    = py::class_<pynari::Instance,pynari::Object,
                 std::shared_ptr<pynari::Instance>>(m, "anari::Instance");
  // -------------------------------------------------------
  auto frame
    = py::class_<pynari::Frame,pynari::Object,
                 std::shared_ptr<pynari::Frame>>(m, "anari::Frame");
  frame.def("render", &pynari::Frame::render);
  frame.def("renderAsync", &pynari::Frame::renderAsync);
  frame.def("ready", &pynari::Frame::ready, py::arg("wait")=false);
  frame.def("discard", &pynari::Frame::discard);
  frame.def("get", &pynari::Frame::get);
  frame.def("map", &pynari::Frame::map);
  frame.def("unmap", &pynari::Frame::unmap);
  frame.def("readGPU", &pynari::Frame::readGPU);
  
  // -------------------------------------------------------
  auto array
    = py::class_<pynari::Array,pynari::Object,
                 std::shared_ptr<pynari::Array>>(m, "anari::Array");
  // // -------------------------------------------------------
  auto context
    = py::class_<pynari::Context,
                 std::shared_ptr<Context>>(m, "anari::Device");
  // integer overload first (see the comment on Object::setParameter
  // above); Python floats then reach set_float, str reaches set_string.
  context.def("setParameter",  &pynari::Context::set_ulong);
  context.def("setParameter",  &pynari::Context::set_float);
  context.def("setParameter",  &pynari::Context::set_string);
  context.def("unsetParameter", &pynari::Context::unset);
  context.def("getProperty", &pynari::Context::getProperty,
              py::arg("name"), py::arg("type"), py::arg("wait")=true);
  context.def("hasParameter", &pynari::Context::hasParameter,
              "whether the device knows the parameter with this type",
              py::arg("type"), py::arg("subtype"),
              py::arg("paramName"), py::arg("paramType"));
  context.def("commitParameters", &pynari::Context::commit);
  context.def("release", &pynari::Context::releaseFromApp);
  
  
  // // -------------------------------------------------------

  m.def("has_cuda_capable_gpu", &pynari::has_cuda_capable_gpu);
  // ANARI error reporting: device errors are printed to stderr; these let
  // scripts detect them (frame.render() raises when raise_on_error is set).
  m.def("error_count", &pynari::error_count);
  m.def("take_errors", &pynari::take_errors);
  m.def("raise_on_error", &pynari::raise_on_error);
  m.def("set_raise_on_error", &pynari::set_raise_on_error);
  m.def("exit_on_fatal_error", &pynari::exit_on_fatal_error);
  m.def("set_exit_on_fatal_error", &pynari::set_exit_on_fatal_error);
  m.def("set_message_queue", &pynari::set_message_queue,
        py::arg("verbosity"));
  m.def("take_messages", &pynari::take_messages);

  // Libraries and their devices, without creating a device.
  m.def("hasLibrary", &pynari::hasLibrary, py::arg("libName"));
  m.def("getDeviceSubtypes", &pynari::getDeviceSubtypes, py::arg("libName"));
  m.def("getDeviceExtensions", &pynari::getDeviceExtensions,
        py::arg("libName"), py::arg("devName")="default");

  context.def("newCamera",  &pynari::Context::newCamera);
  context.def("newGroup",   &pynari::Context::newGroup);
  context.def("newInstance",&pynari::Context::newInstance);
  context.def("newRenderer",&pynari::Context::newRenderer);
  context.def("newSurface", &pynari::Context::newSurface);
  context.def("newSpatialField", &pynari::Context::newSpatialField);
  context.def("newVolume",  &pynari::Context::newVolume);
  context.def("newMaterial",&pynari::Context::newMaterial);
  context.def("newLight",   &pynari::Context::newLight);
  context.def("newWorld",   &pynari::Context::newWorld);
  context.def("newFrame",   &pynari::Context::newFrame);
  context.def("newGeometry",&pynari::Context::newGeometry);
  context.def("newSampler", &pynari::Context::newSampler);
  
  context.def("newArray",   &pynari::Context::newArray);
  context.def("newArray1D", &pynari::Context::newArray1D);
  context.def("newArray2D", &pynari::Context::newArray2D);
  context.def("newArray3D", &pynari::Context::newArray3D);
  context.def("newArray",   &pynari::Context::newArray_objects);
  context.def("newArray1D", &pynari::Context::newArray1D_objects);
  context.def("newInstanceArray", &pynari::Context::newInstanceArray,
              "creates many transform instances at once, and an array of them",
              py::arg("groups"), py::arg("groupIndex"), py::arg("transforms"),
              py::arg("parameters")=py::list(), py::arg("others")=py::list());
  context.def("newArrayRaw", &pynari::Context::newArrayRaw,
              "creates an array of size=(width[,height[,depth]]) elements of "
              "any numerical type with a copy of the memory of the buffer",
              py::arg("type"), py::arg("size"), py::arg("buffer"));

  context.def("getObjectSubtypes",
              &pynari::Context::getObjectSubtypes,
              "returns a list of strings that list all subtypes of the given "
              "ANARI type supported by this device",
              py::arg("type"));
  context.def("getObjectInfo",
              &pynari::Context::getObjectInfo,
              "returns a dictionary that describes the object. "
              "The entry 'description' is a string and gives a high-level "
              "description of the object; the 'parameters' field is "
              "a list of strings that lists which parameters that object "
              "understands (also see getParamterInfo)",
              py::arg("type"),
              py::arg("subtype")="default");
  context.def("getParameterInfo",
              &pynari::Context::getParameterInfo,
              "returns a dictionary that describes a given object type's "
              "parameter of that given name.",
              py::arg("type"),
              py::arg("subtype")="subtype of object class whose param we are querying",
              py::arg("paramName")="name of parameter being queried",
              py::arg("paramType")="type of the parameter being queried");
}
