/**
  ******************************************************************************
  * @file    AIModelFramework.hpp
  * @author  工科女的日常:The Daily Life of An Engineering Girl - RedBook - NewCoder - CSDN_ WeChat Official Account
  * @details link——RedBook: http://xhslink.com/a/ipmoHKmrFZWfb     NewCoder:https://www.nowcoder.com/share/jump/7241315122413047270
  * @version V1.0.0
  * @date    8-April-2026
  * @brief   Header File
  ******************************************************************************
  * @attention
  * Copyright (c) 2026-2036 The Daily Life of An Engineering Girl(工科女的日常).
  * All rights reserved.
  *
  * *----------------------------------------------------------------------------*/
#pragma once

#include "../common/UnifiedDataTypes.hpp"
#include "../common/ProjectDefines.hpp"
#include <onnxruntime_cxx_api.h>
#include <onnxruntime_session_options_config_keys.h>

#ifdef USE_TENSORRT
#include <NvInfer.h>
#include <NvOnnxParser.h>
#endif

#include <opencv2/dnn/dnn.hpp>
#include <memory>
#include <vector>
#include <string>
#include <atomic>
#include <mutex>
#include <unordered_map>
#ifdef USE_PYTHON_INTEGRATION
#include <Python.h>
#endif

namespace MultiProject {

class AIModelFramework : public IAIModel {
public:
    AIModelFramework(ProjectType project_type);
    ~AIModelFramework();

    ErrorCode load_model(const std::string& model_path) override;
    ErrorCode unload_model() override;
    ErrorCode infer(const ModelInput& input, ModelOutput& output) override;
    ErrorCode infer_batch(const std::vector<ModelInput>& inputs,
                         std::vector<ModelOutput>& outputs) override;
    ErrorCode optimize_model() override;
    ErrorCode quantize_model(bool use_int8 = true) override;
    ErrorCode prune_model(float sparsity = 0.5f) override;
    ErrorCode fine_tune(const std::vector<ModelInput>& inputs,
                       const std::vector<ModelOutput>& targets) override;

#ifdef FIRE_DETECTION_PROJECT
    ErrorCode detect_flames(const cv::Mat& image,
                           std::vector<cv::Rect>& flame_boxes,
                           std::vector<float>& confidences);
    ErrorCode estimate_flame_intensity(const cv::Mat& image, float& intensity);
#endif

#ifdef BEARING_VIBRATION_PROJECT
    ErrorCode analyze_vibration_pattern(const std::vector<float>& vibration_data,
                                       std::string& fault_type,
                                       float& severity);
    ErrorCode predict_remaining_life(const std::vector<std::vector<float>>& historical_data,
                                    float& remaining_life_hours);
#endif

    ErrorCode preprocess_input(const RawData& raw_data, ModelInput& model_input);
    ErrorCode postprocess_output(const std::vector<float>& raw_output, ModelOutput& model_output);

    ErrorCode save_model(const std::string& path);
#ifdef USE_TENSORRT
    ErrorCode export_to_tensorrt(const std::string& output_path);
#endif
    ErrorCode update_model_parameters(const std::vector<float>& new_params);

    bool is_model_loaded() const;
    std::string get_model_info() const;
    float get_inference_time() const;
    size_t get_model_size() const;

private:
    class ONNXModel {
    public:
        ONNXModel();
        ~ONNXModel();
        ErrorCode load(const std::string& model_path);
        ErrorCode unload();
        ErrorCode infer(const std::vector<float>& input, std::vector<float>& output);
        bool is_loaded() const;
        std::vector<int64_t> get_input_shape() const;
        std::vector<int64_t> get_output_shape() const;
    private:
        Ort::Env env_;
        Ort::Session session_{nullptr};
        Ort::AllocatorWithDefaultOptions allocator_;
        std::vector<const char*> input_names_;
        std::vector<const char*> output_names_;
        // 新增：存储字符串，确保指针有效
        std::vector<std::string> input_names_str_;
        std::vector<std::string> output_names_str_;
        bool loaded_{false};
    };

#ifdef USE_TENSORRT
    class TensorRTModel {
    public:
        TensorRTModel();
        ~TensorRTModel();
        ErrorCode build_from_onnx(const std::string& onnx_path);
        ErrorCode load_engine(const std::string& engine_path);
        ErrorCode infer(const std::vector<float>& input, std::vector<float>& output);
        bool is_ready() const;
        size_t get_workspace_size() const;
    private:
        class Logger : public nvinfer1::ILogger {
            void log(Severity severity, const char* msg) override {}
        } logger_;
        nvinfer1::ICudaEngine* engine_{nullptr};
        nvinfer1::IExecutionContext* context_{nullptr};
        bool ready_{false};
    };
#endif

#ifdef USE_PYTHON_INTEGRATION
    class PythonModel {
    public:
        PythonModel();
        ~PythonModel();
        ErrorCode initialize();
        ErrorCode load_model(const std::string& model_path);
        ErrorCode infer(const std::vector<float>& input, std::vector<float>& output);
        ErrorCode train(const std::vector<std::vector<float>>& inputs,
                       const std::vector<std::vector<float>>& targets);
    private:
        PyObject* py_module_{nullptr};
        PyObject* py_model_{nullptr};
        bool initialized_{false};
    };
#endif

    class MultiTaskModel {
    public:
        struct TaskOutput {
            std::vector<float> classification_logits;
            std::vector<float> regression_values;
            std::vector<float> detection_boxes;
            std::vector<float> anomaly_scores;
            std::vector<float> task_weights;
        };
        MultiTaskModel();
        ~MultiTaskModel();
        ErrorCode initialize(const std::string& config_path);
        ErrorCode infer(const ModelInput& input, TaskOutput& output);
        ErrorCode update_task_weights(const std::vector<float>& new_weights);
    private:
        class SharedEncoder {
        public:
            ErrorCode encode(const ModelInput& input, std::vector<float>& features);
        private:
            std::vector<std::vector<float>> encoder_layers_;
        };
        class TaskHead {
        public:
            virtual ErrorCode forward(const std::vector<float>& features, std::vector<float>& output) = 0;
            virtual ~TaskHead() = default;
        };
        class ClassificationHead : public TaskHead {
            ErrorCode forward(const std::vector<float>& features, std::vector<float>& output) override;
        };
        class RegressionHead : public TaskHead {
            ErrorCode forward(const std::vector<float>& features, std::vector<float>& output) override;
        };
        class DetectionHead : public TaskHead {
            ErrorCode forward(const std::vector<float>& features, std::vector<float>& output) override;
        };
        class AnomalyHead : public TaskHead {
            ErrorCode forward(const std::vector<float>& features, std::vector<float>& output) override;
        };
        SharedEncoder encoder_;
        std::vector<std::unique_ptr<TaskHead>> task_heads_;
        std::vector<float> task_weights_;
    };

    ProjectType project_type_;
    std::atomic<bool> model_loaded_{false};

    std::unique_ptr<ONNXModel> onnx_model_;
#ifdef USE_TENSORRT
    std::unique_ptr<TensorRTModel> trt_model_;
#endif
#ifdef USE_PYTHON_INTEGRATION
    std::unique_ptr<PythonModel> python_model_;
#endif
    std::unique_ptr<MultiTaskModel> multi_task_model_;

    struct ModelConfig {
        std::string model_type;
        std::vector<int> input_shape;
        std::vector<int> output_shape;
        float mean[3];
        float std[3];
        bool use_fp16;
        int max_batch_size;
#ifdef FIRE_DETECTION_PROJECT
        struct FireDetectionConfig {
            float flame_threshold;
            int min_flame_size;
            bool use_color_features;
            std::vector<std::string> flame_classes;
        } fire_config;
#endif
#ifdef BEARING_VIBRATION_PROJECT
        struct VibrationConfig {
            float normal_vibration_limit;
            float warning_vibration_limit;
            float critical_vibration_limit;
            std::vector<std::string> fault_types;
            bool use_frequency_analysis;
        } vibration_config;
#endif
    } config_;

    uint64_t total_inferences_{0};
    float avg_inference_time_ms_{0.0f};
    std::vector<uint64_t> inference_times_;

    class InferenceCache {
    public:
        InferenceCache(size_t capacity);
        ~InferenceCache();
        bool get(const std::vector<float>& input_hash, std::vector<float>& output);
        void put(const std::vector<float>& input_hash, const std::vector<float>& output);
        void clear();
    private:
        struct CacheEntry {
            std::vector<float> input_hash;
            std::vector<float> output;
            uint64_t timestamp;
        };
        std::vector<CacheEntry> cache_;
        size_t capacity_;
        mutable std::mutex mutex_;
    };
    std::unique_ptr<InferenceCache> inference_cache_;

    ErrorCode load_fire_detection_model(const std::string& model_path);
    ErrorCode load_bearing_vibration_model(const std::string& model_path);
    ErrorCode preprocess_fire_image(const cv::Mat& image, std::vector<float>& tensor);
    ErrorCode preprocess_vibration_data(const std::vector<float>& data, std::vector<float>& tensor);
    ErrorCode postprocess_fire_output(const std::vector<float>& output, ModelOutput& result);
    ErrorCode postprocess_vibration_output(const std::vector<float>& output, ModelOutput& result);
#ifdef USE_TENSORRT
    ErrorCode optimize_with_tensorrt();
#endif
    ErrorCode quantize_with_pytorch();
    ErrorCode prune_with_tfmot();
};

} // namespace MultiProject