/**detect_flames
  ******************************************************************************
  * @file    AIModelFramework.cpp
  * @author  工科女的日常:The Daily Life of An Engineering Girl - RedBook - NewCoder - CSDN_ WeChat Official Account
  * @details link——RedBook: http://xhslink.com/a/ipmoHKmrFZWfb     NewCoder:https://www.nowcoder.com/share/jump/7241315122413047270
  * @version V1.0.0
  * @date    8-April-2026
  * @brief   Source Code File
  ******************************************************************************
  * @attention
  * Copyright (c) 2026-2036 The Daily Life of An Engineering Girl(工科女的日常).
  * All rights reserved.
  *
  * *----------------------------------------------------------------------------*/
#include "AIModelFramework.hpp"
#include <chrono>
#include <iostream>


namespace MultiProject {

AIModelFramework::AIModelFramework(ProjectType project_type) : project_type_(project_type) {
    onnx_model_ = std::make_unique<ONNXModel>();
    inference_cache_ = std::make_unique<InferenceCache>(100);
}

AIModelFramework::~AIModelFramework() = default;

ErrorCode AIModelFramework::load_model(const std::string& model_path) {
    try {
        auto status = onnx_model_->load(model_path);
        if (status == ErrorCode::SUCCESS) {
            model_loaded_ = true;
        }
        return status;
    } catch (const std::exception& e) {
        std::cerr << "load_model exception: " << e.what() << std::endl;
        return ErrorCode::MODEL_LOAD_FAILED;
    }
}


ErrorCode AIModelFramework::unload_model() {
    onnx_model_->unload();
    model_loaded_ = false;
    return ErrorCode::SUCCESS;
}

ErrorCode AIModelFramework::infer(const ModelInput& input, ModelOutput& output) {
    if (!model_loaded_) return ErrorCode::MODEL_NOT_LOADED;

    try {
        auto start = std::chrono::high_resolution_clock::now();

        std::vector<float> tensor;
        if (!input.input_images.empty()) {
            if (input.input_images.empty()) {
                return ErrorCode::INVALID_PARAMETER;
            }
            cv::Mat img = input.input_images[0];
            if (img.empty()) {
                return ErrorCode::INVALID_PARAMETER;
            }

            // ====== 【调试1】检查输入图像基本信息 ======
            std::cout << "【调试1】输入图像: "
                      << img.rows << "x" << img.cols
                      << " channels=" << img.channels()
                      << " type=" << img.type()
                      << std::endl;

            cv::Mat gray;
            if (img.channels() == 3) {
                cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
            } else {
                gray = img;
            }
            if (gray.rows != 224 || gray.cols != 224) {
                cv::resize(gray, gray, cv::Size(224, 224));
            }

            // ====== 【调试2】检查灰度图像素值范围 ======
            double grayMin, grayMax;
            cv::minMaxLoc(gray, &grayMin, &grayMax);
            std::cout << "【调试2】灰度图: "
                      << "min=" << grayMin
                      << " max=" << grayMax
                      << " type=" << gray.type()
                      << std::endl;

            // 归一化：与训练一致 (pixel - 33.405) / 78.795
            cv::Mat float_img;
            gray.convertTo(float_img, CV_32F);
            float_img = (float_img - 33.405f) / 78.795f;

            // ====== 【调试3】检查归一化后的值范围 ======
            double normMin, normMax;
            cv::minMaxLoc(float_img, &normMin, &normMax);
            cv::Scalar normMean = cv::mean(float_img);
            std::cout << "【调试3】归一化后: "
                      << "min=" << normMin
                      << " max=" << normMax
                      << " mean=" << normMean[0]
                      << std::endl;

            int height = float_img.rows;
            int width = float_img.cols;
            tensor.resize(1 * 1 * height * width);
            float* data = tensor.data();

            for (int h = 0; h < height; ++h) {
                for (int w = 0; w < width; ++w) {
                    data[h * width + w] = float_img.at<float>(h, w);
                }
            }

            // ====== 【调试4】检查 tensor 内容 ======
            std::cout << "【调试4】tensor size=" << tensor.size()
                      << ", 前10值: ";
            for (int i = 0; i < std::min(10, (int)tensor.size()); ++i) {
                std::cout << tensor[i] << " ";
            }
            std::cout << std::endl;

        } else if (!input.input_tensors.empty()) {
            tensor = input.input_tensors[0];
        } else {
            return ErrorCode::INVALID_PARAMETER;
        }

        std::vector<float> raw_output;
        auto status = onnx_model_->infer(tensor, raw_output);
        if (status != ErrorCode::SUCCESS) {
            std::cerr << "【调试】onnx_model_->infer 返回错误!" << std::endl;
            return status;
        }

        status = postprocess_output(raw_output, output);
        std::cout << "【调试】postprocess_output 完成，class_name=" << output.classification.class_name
          << ", confidence=" << output.classification.confidence << std::endl;
        if (status != ErrorCode::SUCCESS) return status;

        auto end = std::chrono::high_resolution_clock::now();
        output.inference_time_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();

        total_inferences_++;
        inference_times_.push_back(output.inference_time_us);
        if (inference_times_.size() > 100) inference_times_.erase(inference_times_.begin());

        float sum = 0;
        for (auto t : inference_times_) sum += t;
        avg_inference_time_ms_ = sum / inference_times_.size() / 1000.0f;

        return ErrorCode::SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "infer exception: " << e.what() << std::endl;
        return ErrorCode::MODEL_INFERENCE_FAILED;
    }
}

ErrorCode AIModelFramework::infer_batch(const std::vector<ModelInput>& inputs, std::vector<ModelOutput>& outputs) {
    outputs.resize(inputs.size());
    for (size_t i = 0; i < inputs.size(); ++i) {
        auto status = infer(inputs[i], outputs[i]);
        if (status != ErrorCode::SUCCESS) return status;
    }
    return ErrorCode::SUCCESS;
}

ErrorCode AIModelFramework::optimize_model() {
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode AIModelFramework::quantize_model(bool use_int8) {
    (void)use_int8;
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode AIModelFramework::prune_model(float sparsity) {
    (void)sparsity;
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode AIModelFramework::fine_tune(const std::vector<ModelInput>& inputs,
                                     const std::vector<ModelOutput>& targets) {
    (void)inputs;
    (void)targets;
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode AIModelFramework::preprocess_input(const RawData& raw_data, ModelInput& model_input) {
#ifdef FIRE_DETECTION_PROJECT
    if (!raw_data.images.empty()) {
        model_input.input_images = raw_data.images;
    }
#elif defined(BEARING_VIBRATION_PROJECT)
    if (!raw_data.sensor_data.empty()) {
        model_input.input_tensors.push_back(raw_data.sensor_data);
    }
#endif
    return ErrorCode::SUCCESS;
}

ErrorCode AIModelFramework::postprocess_output(const std::vector<float>& raw_output, ModelOutput& model_output) {
    if (raw_output.empty()) return ErrorCode::INVALID_PARAMETER;

    // ====== 【调试6】postprocess 收到的原始数据 ======
    std::cout << "【调试6】raw_output (共" << raw_output.size() << "个): ";
    for (size_t i = 0; i < raw_output.size(); ++i) {
        std::cout << raw_output[i] << " ";
    }
    std::cout << std::endl;

#ifdef FIRE_DETECTION_PROJECT
    // 火焰检测项目：2 分类
    static const std::vector<std::string> class_names = {
        "normal", "fire"
    };
#elif defined(BEARING_VIBRATION_PROJECT)
    // 轴承振动项目：4 分类
    static const std::vector<std::string> class_names = {
        "denormal", "deballfault", "decagefault", "deouterrace"
    };
#else
    static const std::vector<std::string> class_names = {};
#endif

    int max_idx = 0;
    float max_val = raw_output[0];
    for (size_t i = 1; i < raw_output.size(); ++i) {
        if (raw_output[i] > max_val) {
            max_val = raw_output[i];
            max_idx = i;
        }
    }
    model_output.classification.class_id = max_idx;
    model_output.classification.confidence = max_val;

    if (max_idx >= 0 && max_idx < (int)class_names.size()) {
        model_output.classification.class_name = class_names[max_idx];
    } else {
        model_output.classification.class_name = "Unknown_" + std::to_string(max_idx);
    }

    model_output.model_confidence = max_val;
    return ErrorCode::SUCCESS;
}
ErrorCode AIModelFramework::save_model(const std::string& path) {
    (void)path;
    return ErrorCode::NOT_IMPLEMENTED;
}

#ifdef USE_TENSORRT
ErrorCode AIModelFramework::export_to_tensorrt(const std::string& output_path) {
    (void)output_path;
    return ErrorCode::NOT_IMPLEMENTED;
}
#endif

ErrorCode AIModelFramework::update_model_parameters(const std::vector<float>& new_params) {
    (void)new_params;
    return ErrorCode::NOT_IMPLEMENTED;
}

bool AIModelFramework::is_model_loaded() const {
    return model_loaded_;
}

std::string AIModelFramework::get_model_info() const {
    return "ONNX Model";
}

float AIModelFramework::get_inference_time() const {
    return avg_inference_time_ms_;
}

size_t AIModelFramework::get_model_size() const {
    return 0;
}

// ============================================================================
// 火焰检测项目特有函数实现
// ============================================================================

#ifdef FIRE_DETECTION_PROJECT
ErrorCode AIModelFramework::preprocess_fire_image(const cv::Mat& image, std::vector<float>& tensor) {
    try {
        cv::Mat resized, float_img;
        cv::resize(image, resized, cv::Size(224, 224));
        resized.convertTo(float_img, CV_32F, 1.0/255.0);

        cv::Mat channels[3];
        cv::split(float_img, channels);
        for (int i = 0; i < 3; ++i) {
            channels[i] = (channels[i] - config_.mean[i]) / config_.std[i];
        }
        cv::Mat normalized;
        cv::merge(channels, 3, normalized);

        tensor.resize(1 * 3 * 224 * 224);
        float* data = tensor.data();
        for (int c = 0; c < 3; ++c) {
            for (int h = 0; h < 224; ++h) {
                for (int w = 0; w < 224; ++w) {
                    data[c*224*224 + h*224 + w] = normalized.at<cv::Vec3f>(h, w)[c];
                }
            }
        }
        return ErrorCode::SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "preprocess_fire_image exception: " << e.what() << std::endl;
        return ErrorCode::UNKNOWN_ERROR;
    }
}

ErrorCode AIModelFramework::postprocess_fire_output(const std::vector<float>& output, ModelOutput& result) {
    return postprocess_output(output, result);
}

ErrorCode AIModelFramework::detect_flames(const cv::Mat& image,
                                          std::vector<cv::Rect>& flame_boxes,
                                          std::vector<float>& confidences) {
    (void)image; (void)flame_boxes; (void)confidences;  
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode AIModelFramework::estimate_flame_intensity(const cv::Mat& image, float& intensity) {
    (void)image; 
    intensity = 0.0f;
    return ErrorCode::NOT_IMPLEMENTED;
}
#endif

// ============================================================================
// 轴承振动项目特有函数实现
// ============================================================================

#ifdef BEARING_VIBRATION_PROJECT
ErrorCode AIModelFramework::preprocess_vibration_data(const std::vector<float>& data, std::vector<float>& tensor) {
    tensor = data;
    return ErrorCode::SUCCESS;
}

ErrorCode AIModelFramework::postprocess_vibration_output(const std::vector<float>& output, ModelOutput& result) {
    return postprocess_output(output, result);
}

ErrorCode AIModelFramework::analyze_vibration_pattern(const std::vector<float>& vibration_data,
                                                       std::string& fault_type,
                                                       float& severity) {
    (void)vibration_data;
    fault_type = "Unknown";
    severity = 0.0f;
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode AIModelFramework::predict_remaining_life(const std::vector<std::vector<float>>& historical_data,
                                                    float& remaining_life_hours) {
    (void)historical_data;
    remaining_life_hours = 1000.0f;
    return ErrorCode::NOT_IMPLEMENTED;
}
#endif

// ============================================================================
// ONNXModel 实现
// ============================================================================

AIModelFramework::ONNXModel::ONNXModel() : env_(ORT_LOGGING_LEVEL_WARNING, "MultiProject") {}

ErrorCode AIModelFramework::ONNXModel::load(const std::string& model_path) {
    try {
        Ort::SessionOptions session_options;
        // 基础配置：ORT 线程池设 1，避免与 XNNPACK 冲突
        session_options.SetIntraOpNumThreads(1);
        session_options.AddConfigEntry("session.intra_op.allow_spinning", "0");
        // EXTENDED 及以上会将 Softmax+QL+DQ 融合为在树莓派4B上有 bug 的算子
        // ENABLE_BASIC 只做常量折叠/冗余消除，不触发该融合，输出正常
        session_options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);

        // XNNPACK 用自己的 4 线程
        try {
            std::unordered_map<std::string, std::string> xnnpack_opts = {
                {"intra_op_num_threads", "4"}
            };
            session_options.AppendExecutionProvider("XNNPACK", xnnpack_opts);
            std::cout << "[INFO] XNNPACK execution provider enabled" << std::endl;

        } catch (const Ort::Exception& e) {
            // XNNPACK 不可用时恢复多线程 CPU
            session_options.SetIntraOpNumThreads(4);
            std::cerr << "[WARN] XNNPACK unavailable, using CPU: " << e.what() << std::endl;
        }
        // 加载模型
        session_ = Ort::Session(env_, model_path.c_str(), session_options);

        // 解析输入节点
        Ort::AllocatorWithDefaultOptions allocator;
        size_t num_input_nodes = session_.GetInputCount();
        input_names_str_.resize(num_input_nodes);
        input_names_.resize(num_input_nodes);
        for (size_t i = 0; i < num_input_nodes; ++i) {
            auto input_name = session_.GetInputNameAllocated(i, allocator);
            input_names_str_[i] = input_name.get();
            input_names_[i] = input_names_str_[i].c_str();
        }

        // 解析输出节点
        size_t num_output_nodes = session_.GetOutputCount();
        output_names_str_.resize(num_output_nodes);
        output_names_.resize(num_output_nodes);
        for (size_t i = 0; i < num_output_nodes; ++i) {
            auto output_name = session_.GetOutputNameAllocated(i, allocator);
            output_names_str_[i] = output_name.get();
            output_names_[i] = output_names_str_[i].c_str();
        }

        // 调试：打印模型输入输出信息
        std::cout << "========== 模型加载成功: " << model_path << " ==========" << std::endl;
        std::cout << "  输入节点数: " << num_input_nodes << std::endl;
        for (size_t i = 0; i < num_input_nodes; ++i) {
            auto type_info = session_.GetInputTypeInfo(i);
            auto tensor_info = type_info.GetTensorTypeAndShapeInfo();
            auto shape = tensor_info.GetShape();
            std::cout << "  输入[" << i << "]: name=\"" << input_names_str_[i]
                      << "\", shape=[";
            for (size_t s = 0; s < shape.size(); ++s) {
                if (s > 0) std::cout << ",";
                std::cout << shape[s];
            }
            std::cout << "], type=" << tensor_info.GetElementType() << std::endl;
        }
        std::cout << "  输出节点数: " << num_output_nodes << std::endl;
        for (size_t i = 0; i < num_output_nodes; ++i) {
            auto type_info = session_.GetOutputTypeInfo(i);
            auto tensor_info = type_info.GetTensorTypeAndShapeInfo();
            auto shape = tensor_info.GetShape();
            std::cout << "  输出[" << i << "]: name=\"" << output_names_str_[i]
                      << "\", shape=[";
            for (size_t s = 0; s < shape.size(); ++s) {
                if (s > 0) std::cout << ",";
                std::cout << shape[s];
            }
            std::cout << "], type=" << tensor_info.GetElementType() << std::endl;
        }
        std::cout << "================================================" << std::endl;

        loaded_ = true;
        return ErrorCode::SUCCESS;

    } catch (const std::exception& e) {
        std::cerr << "ONNXModel load exception: " << e.what() << std::endl;
        return ErrorCode::MODEL_LOAD_FAILED;
    }
}
ErrorCode AIModelFramework::ONNXModel::unload() {
    session_ = Ort::Session(nullptr);
    loaded_ = false;
    return ErrorCode::SUCCESS;
}


ErrorCode AIModelFramework::ONNXModel::infer(const std::vector<float>& input, std::vector<float>& output) {
    if (!loaded_) return ErrorCode::MODEL_NOT_LOADED;
    try {
        Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        std::vector<int64_t> input_shape = {1, 1, 224, 224};

        // 获取模型期望的输入类型
        auto input_type_info = session_.GetInputTypeInfo(0);
        auto tensor_info = input_type_info.GetTensorTypeAndShapeInfo();
        auto input_type = tensor_info.GetElementType();

        std::cout << "【调试】模型输入类型: " << input_type << std::endl;

        Ort::Value input_tensor{nullptr};

        if (input_type == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT) {
            // float32 模型：直接用原始数据
            input_tensor = Ort::Value::CreateTensor<float>(
                memory_info, const_cast<float*>(input.data()), input.size(),
                input_shape.data(), input_shape.size());

        } else if (input_type == ONNX_TENSOR_ELEMENT_DATA_TYPE_UINT8) {
            // uint8 量化模型：把归一化后的 float 转回 uint8 (0~255)
            std::vector<uint8_t> uint8_input(input.size());
            for (size_t i = 0; i < input.size(); ++i) {
                // 反归一化: val * std + mean -> 原始像素值
                float pixel = input[i] * 78.795f + 33.405f;
                pixel = std::max(0.0f, std::min(255.0f, pixel));
                uint8_input[i] = static_cast<uint8_t>(pixel + 0.5f);
            }
            input_tensor = Ort::Value::CreateTensor<uint8_t>(
                memory_info, uint8_input.data(), uint8_input.size(),
                input_shape.data(), input_shape.size());

        } else if (input_type == ONNX_TENSOR_ELEMENT_DATA_TYPE_INT8) {
            // int8 量化模型
            std::vector<int8_t> int8_input(input.size());
            for (size_t i = 0; i < input.size(); ++i) {
                float pixel = input[i] * 78.795f + 33.405f;
                float scaled = pixel - 128.0f;
                scaled = std::max(-128.0f, std::min(127.0f, scaled));
                int8_input[i] = static_cast<int8_t>(scaled);
            }
            input_tensor = Ort::Value::CreateTensor<int8_t>(
                memory_info, int8_input.data(), int8_input.size(),
                input_shape.data(), input_shape.size());
        } else {
            std::cerr << "不支持的输入类型: " << input_type << std::endl;
            return ErrorCode::MODEL_INFERENCE_FAILED;
        }

        // 推理
        auto output_tensors = session_.Run(Ort::RunOptions{nullptr},
                                           input_names_.data(), &input_tensor, 1,
                                           output_names_.data(), output_names_.size());

        // 获取输出类型，自动转 float
        auto out_type_info = output_tensors[0].GetTensorTypeAndShapeInfo();
        auto output_type = out_type_info.GetElementType();
        size_t output_size = out_type_info.GetElementCount();

        std::cout << "【调试5】输出类型: " << output_type
                  << ", 元素数: " << output_size << std::endl;

        if (output_type == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT) {
            float* floatarr = output_tensors[0].GetTensorMutableData<float>();
            output.assign(floatarr, floatarr + output_size);

        } else if (output_type == ONNX_TENSOR_ELEMENT_DATA_TYPE_UINT8) {
            uint8_t* data = output_tensors[0].GetTensorMutableData<uint8_t>();
            output.resize(output_size);
            // 将 uint8 输出转为 float 概率 (除以 255)
            for (size_t i = 0; i < output_size; ++i) {
                output[i] = static_cast<float>(data[i]) / 255.0f;
            }

        } else if (output_type == ONNX_TENSOR_ELEMENT_DATA_TYPE_INT8) {
            int8_t* data = output_tensors[0].GetTensorMutableData<int8_t>();
            output.resize(output_size);
            for (size_t i = 0; i < output_size; ++i) {
                output[i] = (static_cast<float>(data[i]) + 128.0f) / 255.0f;
            }
        } else {
            std::cerr << "不支持的输出类型: " << output_type << std::endl;
            return ErrorCode::MODEL_INFERENCE_FAILED;
        }

        std::cout << "【调试5】模型输出: ";
        for (size_t i = 0; i < output_size; ++i) {
            std::cout << output[i] << " ";
        }
        std::cout << std::endl;

        return ErrorCode::SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "ONNXModel infer exception: " << e.what() << std::endl;
        return ErrorCode::MODEL_INFERENCE_FAILED;
    }
}

bool AIModelFramework::ONNXModel::is_loaded() const { return loaded_; }

std::vector<int64_t> AIModelFramework::ONNXModel::get_input_shape() const {
    return {};
}

std::vector<int64_t> AIModelFramework::ONNXModel::get_output_shape() const {
    return {};
}

AIModelFramework::ONNXModel::~ONNXModel() = default;

#ifdef USE_TENSORRT
AIModelFramework::TensorRTModel::TensorRTModel() {}
AIModelFramework::TensorRTModel::~TensorRTModel() {}
ErrorCode AIModelFramework::TensorRTModel::build_from_onnx(const std::string&) { return ErrorCode::NOT_IMPLEMENTED; }
ErrorCode AIModelFramework::TensorRTModel::load_engine(const std::string&) { return ErrorCode::NOT_IMPLEMENTED; }
ErrorCode AIModelFramework::TensorRTModel::infer(const std::vector<float>&, std::vector<float>&) { return ErrorCode::NOT_IMPLEMENTED; }
bool AIModelFramework::TensorRTModel::is_ready() const { return false; }
size_t AIModelFramework::TensorRTModel::get_workspace_size() const { return 0; }
#endif

AIModelFramework::MultiTaskModel::MultiTaskModel() {}
AIModelFramework::MultiTaskModel::~MultiTaskModel() = default;
ErrorCode AIModelFramework::MultiTaskModel::initialize(const std::string&) { return ErrorCode::NOT_IMPLEMENTED; }
ErrorCode AIModelFramework::MultiTaskModel::infer(const ModelInput&, TaskOutput&) { return ErrorCode::NOT_IMPLEMENTED; }
ErrorCode AIModelFramework::MultiTaskModel::update_task_weights(const std::vector<float>&) { return ErrorCode::NOT_IMPLEMENTED; }

AIModelFramework::InferenceCache::InferenceCache(size_t capacity) : capacity_(capacity) {}
AIModelFramework::InferenceCache::~InferenceCache() {}

bool AIModelFramework::InferenceCache::get(const std::vector<float>& input_hash, std::vector<float>& output) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& entry : cache_) {
        if (entry.input_hash.size() == input_hash.size()) {
            bool match = true;
            for (size_t i = 0; i < input_hash.size(); ++i) {
                if (std::abs(entry.input_hash[i] - input_hash[i]) > 1e-6) {
                    match = false;
                    break;
                }
            }
            if (match) {
                output = entry.output;
                return true;
            }
        }
    }
    return false;
}

void AIModelFramework::InferenceCache::put(const std::vector<float>& input_hash, const std::vector<float>& output) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (cache_.size() >= capacity_) {
        cache_.erase(cache_.begin());
    }
    CacheEntry entry;
    entry.input_hash = input_hash;
    entry.output = output;
    entry.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    cache_.push_back(entry);
}

void AIModelFramework::InferenceCache::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    cache_.clear();
}

} // namespace MultiProject