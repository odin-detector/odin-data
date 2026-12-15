/*
 * FrameProcessorPlugin.h
 *
 *  Created on: 2 Jun 2016
 *      Author: gnx91527
 */

#ifndef TOOLS_FILEWRITER_FrameProcessorPlugin_H_
#define TOOLS_FILEWRITER_FrameProcessorPlugin_H_

#include <boost/thread.hpp>
#include <unordered_map>

#include "CallDuration.h"
#include "EndOfAcquisitionFrame.h"
#include "Frame.h"
#include "IFrameCallback.h"
#include "IVersionedObject.h"
#include "IpcChannel.h"
#include "IpcMessage.h"
#include "MetaMessage.h"
#include "MetaMessagePublisher.h"
#include "ParamMetadata.h"

#include "DebugLevelLogger.h"
#include "logging.h"

#include <log4cxx/basicconfigurator.h>
#include <log4cxx/helpers/exception.h>
#include <log4cxx/logger.h>
#include <log4cxx/propertyconfigurator.h>
using namespace log4cxx;
using namespace log4cxx::helpers;

namespace FrameProcessor {

/** Abstract plugin class, providing the IFrameCallback interface.
 *
 * All frame processor plugins must subclass this class. It provides the
 * IFrameCallback interface and associated WorkQueue for transferring
 * Frame objects between plugins. It also provides methods for configuring
 * plugins and for retrieving status from plugins.
 */
class FrameProcessorPlugin : public IFrameCallback<FrameProcessorPlugin>,
                             public OdinData::IVersionedObject,
                             public MetaMessagePublisher {
public:
    FrameProcessorPlugin();
    virtual ~FrameProcessorPlugin();
    void set_name(const std::string& name);
    std::string get_name() const;
    void set_error(const std::string& msg);
    void set_warning(const std::string& msg);
    void clear_errors();
    virtual bool reset_statistics();
    std::vector<std::string> get_errors();
    std::vector<std::string> get_warnings();
    void inject_EOA();
    virtual void configure(OdinData::IpcMessage& config, OdinData::IpcMessage& reply);
    virtual void requestConfiguration(OdinData::IpcMessage& reply);

    /** Request the plugin's configuration and status Metadata.
     * \param[out] reply - Response IpcMessage with current config metadata.
     */
    __attribute__((always_inline)) void request_configuration_metadata(OdinData::IpcMessage& reply) const
    {
        auto end = config_metadata_.end();
        for (auto itr = config_metadata_.begin(); itr != end; ++itr) {
            add_metadata(reply, *itr);
        }
    }
    __attribute__((always_inline)) void request_status_metadata(OdinData::IpcMessage& reply) const
    {
        auto end = status_metadata_.end();
        for (auto itr = status_metadata_.begin(); itr != end; ++itr) {
            add_metadata(reply, *itr);
        }
    }
    virtual void execute(const std::string& command, OdinData::IpcMessage& reply);
    virtual std::vector<std::string> requestCommands();
    virtual void status(OdinData::IpcMessage& status);
    void add_performance_stats(OdinData::IpcMessage& status);
    void reset_performance_stats();
    void version(OdinData::IpcMessage& status);
    /**
     * Registers another plugin for frame callbacks from this plugin.
     *
     * The callback interface (which will be another plugin) is stored in
     * our map, indexed by name. If the callback already exists within our
     * map then this is a no-op.
     *
     * @param[in] name - Index of the callback (plugin index).
     * @param[in] cb - Pointer to an IFrameCallback interface (plugin).
     * @param[in] blocking - Whether call should block.
     */
    template <typename CallBackDerivedClass>
    void register_callback(
        const std::string& name,
        boost::shared_ptr<IFrameCallback<CallBackDerivedClass>> cb,
        bool blocking = false
    )
    {
        if (blocking) {
            if (callbacks_.count(name) != 0) {
                LOG4CXX_WARN(
                    log4cxx::Logger::getLogger("FP.FrameProcessorPlugin"),
                    "Non-blocking callback " << name << " already registered with " << name_
                                             << ". Must be removed before adding blocking callback"
                );
            }
            // Check if we own the callback already
            else if (blocking_callbacks_.count(name) == 0) {
                LOG4CXX_DEBUG_LEVEL(
                    1, log4cxx::Logger::getLogger("FP.FrameProcessorPlugin"),
                    "Registering blocking callback " << name << " with " << name_
                );
                // Record the callback pointer
                blocking_callbacks_[name] = cb->callback_func();
            }
        } else {
            if (blocking_callbacks_.count(name) != 0) {
                LOG4CXX_WARN(
                    log4cxx::Logger::getLogger("FP.FrameProcessorPlugin"),
                    "Blocking callback " << name << " already registered with " << name_
                                         << ". Must be removed before adding non-blocking callback"
                );
            }
            // Check if we own the callback already
            else if (callbacks_.count(name) == 0) {
                LOG4CXX_DEBUG_LEVEL(
                    1, log4cxx::Logger::getLogger("FP.FrameProcessorPlugin"),
                    "Registering non-blocking callback " << name << " with " << name_
                );
                // Record the callback pointer
                callbacks_.emplace(name, std::ref(cb->getWorkQueue()));
            }
        }
    }
    void remove_callback(const std::string& name);
    void remove_all_callbacks();
    void callback(boost::shared_ptr<Frame> frame);
    void notify_end_of_acquisition() const
    {
        // Create an EndOfAcquisitionFrame object and push it through the processing chain
        this->push(boost::make_shared<EndOfAcquisitionFrame>());
    }
    /** return the latest ts of config/status metadata for this plugin instance */
    __attribute__((always_inline)) int64_t get_config_ts() const
    {
        return this->config_ts_;
    }
    __attribute__((always_inline)) int64_t get_status_ts() const
    {
        return this->status_ts_;
    }

protected:
    /** Mutex to make accessing error_messages_ threadsafe */
    std::mutex mutex_;
    /** function to update the config time-stamp! */
    __attribute__((always_inline)) void update_config_ts(void)
    {
        auto time_stamp_ms = std::chrono::time_point_cast<std::chrono::microseconds>(std::chrono::steady_clock::now());
        auto val = std::chrono::duration_cast<std::chrono::microseconds>(time_stamp_ms.time_since_epoch());
        this->config_ts_ = val.count();
    }
    /** function to update the status time-stamp! */
    __attribute__((always_inline)) void update_status_ts(void)
    {
        auto time_stamp_ms = std::chrono::time_point_cast<std::chrono::microseconds>(std::chrono::steady_clock::now());
        auto val = std::chrono::duration_cast<std::chrono::microseconds>(time_stamp_ms.time_since_epoch());
        this->status_ts_ = val.count();
    }
    void push(boost::shared_ptr<Frame> frame) const;
    void push(const std::string& plugin_name, boost::shared_ptr<Frame> frame) const;

    using ParameterMetadataMap_t = std::unordered_map<std::string, ParamMetadata>;
    using All_val_vec_t = std::vector<ParamMetadata::allowed_values_t>;
    using PMD = struct ParamMetadata;
    using PMDA = PMD::AccessMode;
    using PMDD = PMD::Datatype;

    // template type traits alias to enforce the DataType passed into function
    template <typename TYPE> using is_all_vals_vec = std::is_same<typename std::decay<TYPE>::type, All_val_vec_t>;
    template <typename TYPE> using is_datatype = std::is_same<typename std::decay<TYPE>::type, ParamMetadata::Datatype>;
    template <typename TYPE>
    using is_str_conv = std::is_convertible<TYPE, std::string>; // can convert TYPE to std::string
    template <typename DataType_, typename Allowed_>
    using enableif_t = typename std::enable_if<
        (is_str_conv<DataType_>::value || is_datatype<DataType_>::value) && is_all_vals_vec<Allowed_>::value>::type;
    template <typename DataType_>
    using enableif_str_or_datatype_t =
        typename std::enable_if<is_str_conv<DataType_>::value || is_datatype<DataType_>::value>::type;

    /**
     * Helper functions construct the hash_map's elements in-place
     * @param[in] param: key for the ParamMetadata value-object. it is moved to trigger the move-semantics
     *                                    of the key-element in the pair
     * @param[in] access_mode, min, max: arguments for ParamMetadata's constructor. They are not moved
     *                                    since the constructor of ParamMetadata accepts lvalues as references.
     * @param[in] type:           For this argument, the template function ONLY allows std::string
     *                                    convertible types OR ParamMetadata::Datatype enum values to be passed im!
     * @param[in] allowed_values: For this argument, the template function ONLY allows
     *                                    std::vector<ParamMetadata::allowed_values_t> types to be passed in!
     *
     * Illustrative Usecase in YourPlugin.
     * Where YourPlugin::CONFIG_PARAM[N] is your parameter's string:
     *
     *    using PMD  = struct ParamMetadata;
     *    using PMDA = PMD::AccessMode; // Alias for the AccessMode enums scope
     *    using PMDD = PMD::Datatype;   // Alias for the Datatype enums scope
     *
     ***  // 2nd overload is instantiated 'min', 'max' and 'allowed_values' ALL UNSET state
     *    add_config_param_metadata(YourPlugin::CONFIG_PARAM1, PMDD::STRING_T, PMDA::READ_WRITE);
     *
     ***  // 1st overload is instantiated NOTE that a custom string - ("DOUBLE_ARRAY"), was passed to DataType argument
     *    // allowed_values argument is: {"align1", "align2"}.
     *    add_config_param_metadata("MY_PLUGIN_PARAM_STRING", "DOUBLE_ARRAY", PMDA::READ_ONLY, {"align1", "align2"});
     *
     ***  // 2nd overload is instantiated only 'min' is set to 1, 'max' and 'allowed_values' UNSET state
     *    add_config_param_metadata(YourPlugin::CONFIG_PARAM3, PMDD::UINT_T, PMDA::READ_WRITE, 1);
     */
    template <typename DataType, typename Allowed_ = All_val_vec_t, typename = enableif_t<DataType, Allowed_>>
    auto add_config_param_metadata(
        std::string param,
        DataType type,
        ParamMetadata::AccessMode access_mode,
        Allowed_&& allowed_values
    ) -> void
    {
        config_metadata_[param] = ParamMetadata { type, access_mode, allowed_values, PMD::MIN_UNSET, PMD::MAX_UNSET };
    }

    template <typename DataType, typename = enableif_str_or_datatype_t<DataType>>
    auto add_config_param_metadata(
        std::string param,
        DataType type,
        ParamMetadata::AccessMode access_mode,
        int32_t min = ParamMetadata::MIN_UNSET,
        int32_t max = ParamMetadata::MAX_UNSET
    ) -> void
    {
        std::vector<ParamMetadata::allowed_values_t>
            allowed_vals {}; // This allows us to forward the vector as an lvalue reference to the constructor
        config_metadata_[param] = ParamMetadata { type, access_mode, allowed_vals, min, max };
    }

    template <typename DataType, typename Allowed_ = All_val_vec_t, typename = enableif_t<DataType, Allowed_>>
    auto add_status_param_metadata(
        std::string param,
        DataType type,
        ParamMetadata::AccessMode access_mode,
        Allowed_&& allowed_values
    ) -> void
    {
        status_metadata_[param] = ParamMetadata { type, access_mode, allowed_values, PMD::MIN_UNSET, PMD::MAX_UNSET };
    }

    template <typename DataType, typename = enableif_str_or_datatype_t<DataType>>
    auto add_status_param_metadata(
        std::string param,
        DataType type,
        ParamMetadata::AccessMode access_mode,
        int32_t min = ParamMetadata::MIN_UNSET,
        int32_t max = ParamMetadata::MAX_UNSET
    ) -> void
    {
        std::vector<ParamMetadata::allowed_values_t>
            allowed_vals {}; // This allows us to forward the vector as an lvalue reference to the constructor
        status_metadata_[param] = ParamMetadata { type, access_mode, allowed_vals, min, max };
    }

private:
    ParameterMetadataMap_t config_metadata_;
    ParameterMetadataMap_t status_metadata_;

    /** Metadata helper function (implicitly inlined)
     *  \param [in]  metadata - metadata struct to be read from
     *  \param [out] message  - IpcMessage to be appended with metadata
     */
    void add_metadata(OdinData::IpcMessage& message, const ParameterMetadataMap_t::value_type& metadata) const
    {
        std::string param_prefix;
        param_prefix.reserve(128);
        param_prefix = "metadata/" + this->get_name() + '/' + metadata.first + '/';
        message.set_param(param_prefix + "type", metadata.second.datatype_as_string());
        message.set_param(param_prefix + "access_mode", metadata.second.access_mode_as_string());
        if (metadata.second.min_ != ParamMetadata::MIN_UNSET) {
            message.set_param(param_prefix + "min", metadata.second.min_);
        }
        if (metadata.second.max_ != ParamMetadata::MAX_UNSET) {
            message.set_param(param_prefix + "max", metadata.second.max_);
        }
        param_prefix += "allowed_values[]";

        struct VariantVisitor : public boost::static_visitor<void> {
            VariantVisitor(OdinData::IpcMessage& message, std::string& param_prefix) :
                message_ { message },
                param_prefix_ { param_prefix }
            {
            }
            void operator()(const std::string& val) const
            {
                message_.set_param(param_prefix_, val);
            }
            void operator()(int val) const
            {
                message_.set_param(param_prefix_, val);
            }
            void operator()(boost::blank) const
            {
                return;
            }
            OdinData::IpcMessage& message_;
            std::string param_prefix_;
        };
        for (const auto& it : metadata.second.allowed_values_) {
            boost::apply_visitor(VariantVisitor(message, param_prefix), it);
        }
    }

    /**
     * This is called by the callback method when any new frames have
     * arrived and must be overridden by child classes.
     *
     * \param[in] frame - Pointer to the frame.
     */
    virtual void process_frame(boost::shared_ptr<Frame> frame) = 0;
    virtual void process_end_of_acquisition();

    /** Name of this plugin */
    std::string name_;
    /** Map of registered plugins for callbacks, indexed by name */
    std::unordered_map<std::string, std::reference_wrapper<WorkQueue<boost::shared_ptr<Frame>>>> callbacks_;
    /** Map of registered plugins for blocking callbacks, indexed by name */
    std::unordered_map<std::string, std::function<void(boost::shared_ptr<Frame>)>> blocking_callbacks_;
    /** Error message array */
    std::vector<std::string> error_messages_;
    /** Warning message array */
    std::vector<std::string> warning_messages_;
    /** process_frame performance stats */
    CallDuration process_duration_;
    /** time-stamp to represent the version of config structure */
    int64_t config_ts_;
    /** time-stamp to represent the version of status structure */
    int64_t status_ts_;
};

} /* namespace FrameProcessor */

#endif /* TOOLS_FILEWRITER_FrameProcessorPlugin_H_ */
