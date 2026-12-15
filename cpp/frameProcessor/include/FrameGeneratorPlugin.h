/*
 * FrameGeneratorPlugin.h
 *
 *  Created on: 9 Dec. 2026
 *      Author: Famous Alele
 */
#include <IFrameCallback.h>
#include <hdf5_hl.h>

#include "DebugLevelLogger.h"
#include "logging.h"

#include <log4cxx/basicconfigurator.h>
#include <log4cxx/helpers/exception.h>
#include <log4cxx/logger.h>
#include <log4cxx/propertyconfigurator.h>
using namespace log4cxx;
using namespace log4cxx::helpers;

#ifndef FRAMEGENETORPLUGIN_H_
#define FRAMEGENETORPLUGIN_H_
namespace FrameProcessor {
class FrameGeneratorPlugin : IFrameCallback<FrameGeneratorPlugin> {
public:
    FrameGeneratorPlugin(
        std::string& /*h5_dataset_path*/,
        uint16_t /*core_pin = std::numeric_limits<uint16_t>::max()*/
    ) :
        run_ { false }
    {
        callbacks_.reserve(32);
    }

    void callback(boost::shared_ptr<Frame> /*ptr*/) const
    {
    }

    /**
     * Registers another plugin for frame callbacks from this plugin.
     *
     * The callback interface (which will be another plugin) is stored in
     * our map, indexed by name. If the callback already exists within our
     * map then this is a no-op.
     *
     * @param[in] name - Index of the callback (plugin index).
     * @param[in] cb - Pointer to an IFrameCallback interface (plugin).
     */
    template <typename CallBackDerivedClass>
    void register_callback(const std::string& name, boost::shared_ptr<IFrameCallback<CallBackDerivedClass>> cb)
    {
        LOG4CXX_DEBUG_LEVEL(
            1, log4cxx::Logger::getLogger("FP.FrameGeneratorPlugin"),
            "Registering non-blocking callback " << name << " with " << name_
        );
        // Record the callback pointer
        callbacks_.push_back({ name, std::ref(cb->getWorkQueue()) });
    }

    void simulate()
    {
    }

private:
    std::thread thr_;
    std::string h5_path_;
    std::string name_;
    std::vector<std::pair<std::string, std::reference_wrapper<WorkQueue<boost::shared_ptr<Frame>>>>> callbacks_;
    hid_t file;
    hid_t dset_id;
    hid_t dspace_id;
    std::atomic<bool> run_;
};
}

#endif // end FRAMEGENETORPLUGIN_H_
