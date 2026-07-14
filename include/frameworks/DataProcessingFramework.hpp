/**
  ******************************************************************************
  * @file    DataProcessingFramework.hpp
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
#include <opencv2/opencv.hpp>
#include <vector>
#include <memory>
#include <unordered_map>
#include <mutex>
#include <cmath>
#include <fftw3.h>

namespace MultiProject {

class DataProcessingFramework : public IDataProcessor {
public:
    DataProcessingFramework();
    ~DataProcessingFramework() override;

    ErrorCode process_data(const RawData& raw_data, ProcessedData& processed_data) override;
    ErrorCode extract_features(const RawData& raw_data, std::vector<float>& features) override;
    ErrorCode augment_data(RawData& data) override;
    ErrorCode fuse_data(const std::vector<RawData>& multi_source_data, RawData& fused_data) override;

#ifdef FIRE_DETECTION_PROJECT
    // 火焰检测项目：保留原有预处理方法（如果需要）
    ErrorCode preprocess_fire_image(const cv::Mat& image, cv::Mat& output_224x224x3);
    ErrorCode extract_flame_features(const cv::Mat& image, std::vector<float>& features);
#endif

#ifdef BEARING_VIBRATION_PROJECT
    // 振动项目：生成单通道时频图
    ErrorCode compute_cwt_image(const std::vector<float>& signal, cv::Mat& output_image);
    // 特征提取（可选）
    ErrorCode extract_vibration_features(const std::vector<float>& vibration_data, std::vector<float>& features);
#endif

    // 通用数据操作
    ErrorCode normalize_data(std::vector<float>& data, float min_val = 0.0f, float max_val = 1.0f);
    ErrorCode apply_noise_reduction(std::vector<float>& data);
    ErrorCode segment_image(const cv::Mat& image, std::vector<cv::Mat>& segments);

    ErrorCode configure(const std::string& config_json);
    std::string get_config() const;

private:
    struct ProcessingConfig {
        struct ImageConfig {
            int target_width = 224;
            int target_height = 224;
            bool keep_aspect_ratio = false;
            int interpolation_method = cv::INTER_LINEAR;
            bool convert_to_rgb = true;
            std::vector<float> mean = {0.485f, 0.456f, 0.406f};
            std::vector<float> std = {0.229f, 0.224f, 0.225f};
        } image;
        struct SignalConfig {
            int fft_size = 1024;
            float sampling_rate = 50000.0f;       // 振动采样率
            float low_pass_freq = 20000.0f;
            float high_pass_freq = 10.0f;
            bool enable_bandpass = true;
            bool enable_normalization = true;
            // 小波配置
            int cwt_scales = 128;
            float cwt_center_freq = 1.0f;         // Morlet 中心频率
            float bandwidth = 1.5f;               // [v2.0] cmor100-1 → cmor1.5-1，时频分辨率均衡
        } signal;
        struct FeatureConfig {
            int num_features = 20;
            bool extract_time_features = true;
            bool extract_freq_features = true;
            bool extract_statistical_features = true;
            bool use_pca = false;
            int pca_components = 10;
        } feature;
        struct AugmentationConfig {
            bool enable_augmentation = false;
            float rotation_range = 10.0f;
            float zoom_range = 0.1f;
            float brightness_range = 0.2f;
            float contrast_range = 0.2f;
            bool add_noise = false;
            float noise_level = 0.05f;
        } augmentation;
    } config_;

    std::atomic<bool> initialized_{false};

    class SignalFilter {
    public:
        ErrorCode init_bandpass(float low_freq, float high_freq, float sample_rate);
        ErrorCode apply_filter(const std::vector<float>& input, std::vector<float>& output);
    private:
        std::vector<float> b_coeffs_;
        std::vector<float> a_coeffs_;
        std::vector<float> prev_input_;
        std::vector<float> prev_output_;
    };
    std::unique_ptr<SignalFilter> signal_filter_;

    class FeatureExtractor {
    public:
        ErrorCode extract_time_features(const std::vector<float>& data, std::vector<float>& features);
        ErrorCode extract_freq_features(const std::vector<float>& data, float sample_rate, std::vector<float>& features);
        ErrorCode extract_statistical_features(const std::vector<float>& data, std::vector<float>& features);
    };
    std::unique_ptr<FeatureExtractor> feature_extractor_;

    ErrorCode initialize();
    ErrorCode resize_to_224x224(const cv::Mat& input, cv::Mat& output);
    ErrorCode convert_to_grayscale(const cv::Mat& input, cv::Mat& output);
    ErrorCode apply_histogram_equalization(cv::Mat& image);
    ErrorCode signal_to_spectrogram(const std::vector<float>& signal, cv::Mat& spectrogram);

    class ProcessingCache {
    public:
        bool get_cached(const std::string& key, cv::Mat& result);
        void set_cached(const std::string& key, const cv::Mat& value);
        void clear();
    private:
        std::unordered_map<std::string, cv::Mat> cache_;
        mutable std::mutex mutex_;
    };
    std::unique_ptr<ProcessingCache> cache_;
};

} // namespace MultiProject
