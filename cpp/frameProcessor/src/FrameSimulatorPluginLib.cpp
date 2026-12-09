/*
 * FrameSimulatorPluginLib.cpp
 *
 *  Created on: 9 Dec 2026
 *      Author: Famous Alele
 */
#include "FrameSimulatorPluginLib.h"
#include "ClassLoader.h"

namespace FrameProcessor {
/**
 * Registration of this plugin through the ClassLoader.  This macro
 * registers the class without needing to worry about name mangling
 */
REGISTER(IFrameCallback, FrameSimulatorPlugin, "FrameSimulatorPlugin");

} // namespace FrameProcessor
