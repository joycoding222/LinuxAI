/**
  ******************************************************************************
  * @file    DataProcessingFramework.cpp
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
#include "DataProcessingFramework.hpp"
#include <cmath>
#include <iostream>
#include <chrono>
#include <cfloat>
#include <numeric>
#include <fftw3.h>
#include <complex>
#include <opencv2/opencv.hpp>
#include <vector>
#include <algorithm>

namespace MultiProject {

// ============================================================================
// [v4.0] 预处理工具函数
// ============================================================================

#ifdef BEARING_VIBRATION_PROJECT
// ── 轴承振动：融合前增强（CLAHE + Unsharp Masking）
// 对应 Python：enhance_before_fusion(sigma=1.0, strength=1.5 → ksize=7)
// ── 轴承振动：融合前增强（CLAHE + Unsharp Masking）
// 对应 Python：enhance_before_fusion(sigma=1.0, strength=1.5 → ksize=7)
//
// [v17.1 FIX] 中间类型 CV_8U → CV_32F
//   Python cv2.addWeighted(CV_8U, CV_8U) 内部以 float64 计算，最终 round+saturate。
//   C++ cv::addWeighted(CV_8U → CV_8U) 以 float32 计算，saturate_cast<uint8> 截断。
//   两者在高 strength（1.5）下对 [100,200] 区间像素产生系统性 ±1~2 误差。
//
//   修复：将 enhanced/blurred 先升到 CV_32F，用 float64 系数做 addWeighted（输出 CV_32F），
//   再 round+clamp[0,255] 转回 CV_8U，完全对齐 Python 行为。
static cv::Mat enhance_before_fusion(const cv::Mat& img,
                                      double clahe_clip      = 3.0,
                                      int    clahe_tile      = 8,
                                      double unsharp_sigma   = 1.0,
                                      double unsharp_strength = 1.5)
{
    CV_Assert(img.type() == CV_8U);
    // ① CLAHE
    cv::Ptr<cv::CLAHE> clahe = cv::createCLAHE(clahe_clip,
                                                cv::Size(clahe_tile, clahe_tile));
    cv::Mat enhanced;
    clahe->apply(img, enhanced);

    // ② Unsharp Masking — 用 CV_32F 中间类型精确对齐 Python float64 路径
    int ksize = static_cast<int>(6 * unsharp_sigma + 1);
    if (ksize % 2 == 0) ksize += 1;
    cv::Mat blurred;
    cv::GaussianBlur(enhanced, blurred, cv::Size(ksize, ksize), unsharp_sigma);

    // 升到 float32，addWeighted 输出也是 float32
    cv::Mat enh_f, blur_f, sharp_f;
    enhanced.convertTo(enh_f,  CV_32F);
    blurred.convertTo(blur_f, CV_32F);
    cv::addWeighted(enh_f,  1.0 + unsharp_strength,
                    blur_f, -unsharp_strength, 0.0, sharp_f);

    // round + saturate → uint8（对齐 Python np.clip(sharpened,0,255).astype(uint8)）
    cv::Mat result;
    sharp_f.convertTo(result, CV_8U);   // OpenCV saturate_cast + round
    return result;
}

// ── 轴承振动：融合后处理（CLAHE + Unsharp Masking）
// 对应 Python：postprocess_fused(sigma=0.8, strength=1.2 → ksize=5)
//
// [v17.1 FIX] 同 enhance_before_fusion，中间改用 CV_32F
static cv::Mat postprocess_fused(const cv::Mat& img,
                                  double clahe_clip      = 4.0,
                                  int    clahe_tile      = 8,
                                  double unsharp_sigma   = 0.8,
                                  double unsharp_strength = 1.2)
{
    CV_Assert(img.type() == CV_8U);
    // ① CLAHE
    cv::Ptr<cv::CLAHE> clahe = cv::createCLAHE(clahe_clip,
                                                cv::Size(clahe_tile, clahe_tile));
    cv::Mat enhanced;
    clahe->apply(img, enhanced);

    // ② Unsharp Masking — 用 CV_32F 中间类型精确对齐 Python float64 路径
    int ksize = static_cast<int>(6 * unsharp_sigma + 1);
    if (ksize % 2 == 0) ksize += 1;
    cv::Mat blurred;
    cv::GaussianBlur(enhanced, blurred, cv::Size(ksize, ksize), unsharp_sigma);

    cv::Mat enh_f, blur_f, sharp_f;
    enhanced.convertTo(enh_f,  CV_32F);
    blurred.convertTo(blur_f, CV_32F);
    cv::addWeighted(enh_f,  1.0 + unsharp_strength,
                    blur_f, -unsharp_strength, 0.0, sharp_f);

    cv::Mat result;
    sharp_f.convertTo(result, CV_8U);
    return result;
}
#endif // BEARING_VIBRATION_PROJECT

#ifdef FIRE_DETECTION_PROJECT
// ── 火焰检测：BGR → 火焰偏向灰度（float32 直接输出，不做 uint8 截断）
// 对应 Python：fire_biased_gray(R×0.50 + G×0.40 + B×0.10)
static cv::Mat fire_biased_gray(const cv::Mat& bgr_img,
                                 float fire_r = 0.50f,
                                 float fire_g = 0.40f,
                                 float fire_b = 0.10f)
{
    std::vector<cv::Mat> ch;
    cv::split(bgr_img, ch);
    cv::Mat b32, g32, r32;
    ch[0].convertTo(b32, CV_32F);
    ch[1].convertTo(g32, CV_32F);
    ch[2].convertTo(r32, CV_32F);
    if (bgr_img.channels() == 1) {
        return b32;
    }
    return fire_r * r32 + fire_g * g32 + fire_b * b32;
}

// ── 火焰检测：融合后处理（防黑兜底 + CLAHE）
// 对应 Python：fire_postprocess(clahe_clip=2.5, dark_thresh=30)
static cv::Mat fire_postprocess(const cv::Mat& img,
                                 float clahe_clip  = 2.5f,
                                 int   clahe_tile  = 8,
                                 int   dark_thresh = 30)
{
    CV_Assert(img.type() == CV_8U);
    cv::Mat result = img.clone();
    double max_val;
    cv::minMaxLoc(result, nullptr, &max_val);
    if (static_cast<int>(max_val) < dark_thresh) {
        cv::normalize(result, result, 0, 100, cv::NORM_MINMAX);
    }
    cv::Ptr<cv::CLAHE> clahe = cv::createCLAHE(
        clahe_clip, cv::Size(clahe_tile, clahe_tile));
    cv::Mat out;
    clahe->apply(result, out);
    return out;
}
#endif // FIRE_DETECTION_PROJECT


// ============================================================================
// [v4.0] CrossCorrelationWeightedFusion (CCWF)
// ============================================================================

// float32 归一化互相关（与 Python _ncc_f32 完全一致）
static float ncc_f32_block(const cv::Mat& p1_f32, const cv::Mat& p2_f32)
{
    const int n = p1_f32.rows * p1_f32.cols;
    if (n == 0) return 0.0f;
    float s1 = 0.0f, s2 = 0.0f;
    for (int r = 0; r < p1_f32.rows; ++r) {
        const float* row1 = p1_f32.ptr<float>(r);
        const float* row2 = p2_f32.ptr<float>(r);
        for (int c = 0; c < p1_f32.cols; ++c) {
            s1 += row1[c];
            s2 += row2[c];
        }
    }
    const float m1 = s1 / n;
    const float m2 = s2 / n;
    float num = 0.0f, den1 = 0.0f, den2 = 0.0f;
    for (int r = 0; r < p1_f32.rows; ++r) {
        const float* row1 = p1_f32.ptr<float>(r);
        const float* row2 = p2_f32.ptr<float>(r);
        for (int c = 0; c < p1_f32.cols; ++c) {
            const float d1 = row1[c] - m1;
            const float d2 = row2[c] - m2;
            num  += d1 * d2;
            den1 += d1 * d1;
            den2 += d2 * d2;
        }
    }
    const float denom = std::sqrt(den1 * den2);
    if (denom < 1e-6f) return 0.0f;
    return num / denom;
}

// 统一互相关加权融合
static cv::Mat ccwf_fuse(const std::vector<cv::Mat>& gray_f32_imgs,
                          int img_size   = 224,
                          int block_size = 8)
{
    const int n_imgs = static_cast<int>(gray_f32_imgs.size());
    cv::Mat fused = cv::Mat::zeros(img_size, img_size, CV_32F);

    for (int y = 0; y < img_size; y += block_size) {
        const int ye = std::min(y + block_size, img_size);
        const int bh = ye - y;
        for (int x = 0; x < img_size; x += block_size) {
            const int xe = std::min(x + block_size, img_size);
            const int bw = xe - x;
            const cv::Rect roi(x, y, bw, bh);

            std::vector<float> w(n_imgs, 0.5f);
            for (int i = 0; i < n_imgs; ++i) {
                float ncc_sum = 0.0f;
                int   cnt     = 0;
                for (int j = 0; j < n_imgs; ++j) {
                    if (i == j) continue;
                    cv::Mat p1 = gray_f32_imgs[i](roi).clone();
                    cv::Mat p2 = gray_f32_imgs[j](roi).clone();
                    const float ncc = ncc_f32_block(p1, p2);
                    ncc_sum += (ncc + 1.0f) * 0.5f;
                    ++cnt;
                }
                w[i] = (cnt > 0) ? (ncc_sum / cnt) : 0.5f;
            }

            float w_sum = 0.0f;
            for (float wi : w) w_sum += wi;
            if (w_sum < 1e-6f) w_sum = 1.0f;

            cv::Mat patch_fused = cv::Mat::zeros(bh, bw, CV_32F);
            for (int k = 0; k < n_imgs; ++k) {
                patch_fused += w[k] * gray_f32_imgs[k](roi);
            }
            patch_fused /= w_sum;
            patch_fused.copyTo(fused(roi));
        }
    }

    cv::Mat result, result_u8;
    cv::normalize(fused, result, 0, 255, cv::NORM_MINMAX);
    result.convertTo(result_u8, CV_8U);
    return result_u8;
}


// ============================================================================
// DataProcessingFramework 实现
// ============================================================================

DataProcessingFramework::DataProcessingFramework() {
    signal_filter_     = std::make_unique<SignalFilter>();
    feature_extractor_ = std::make_unique<FeatureExtractor>();
    cache_             = std::make_unique<ProcessingCache>();
}

DataProcessingFramework::~DataProcessingFramework() = default;

ErrorCode DataProcessingFramework::process_data(const RawData& raw_data,
                                                 ProcessedData& processed_data) {
    processed_data.processing_timestamp =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

#ifdef FIRE_DETECTION_PROJECT
    if (!raw_data.images.empty() && raw_data.images.size() == 3) {
        std::vector<cv::Mat> gray_f32;
        gray_f32.reserve(3);
        for (const auto& src : raw_data.images) {
            cv::Mat resized;
            if (src.cols != 224 || src.rows != 224) {
                cv::resize(src, resized, cv::Size(224, 224), 0, 0, cv::INTER_LINEAR);
            } else {
                resized = src;
            }
            cv::Mat gray_f = fire_biased_gray(resized);
            gray_f32.push_back(gray_f);
        }

        cv::Mat fused = ccwf_fuse(gray_f32);
        fused = fire_postprocess(fused);
        cv::imwrite("test_cpp_img_fused.png", fused);

        if (raw_data.source_name.rfind("FIRE_PARAM|", 0) == 0) {
            FILE* fp = std::fopen("test_cpp_img_fused_fire.txt", "w");
            if (fp) {
                std::string s = raw_data.source_name;
                auto get_val = [&](const std::string& key) -> std::string {
                    auto p = s.find(key + "=");
                    if (p == std::string::npos) return "";
                    p += key.size() + 1;
                    auto e = s.find("|", p);
                    return s.substr(p, (e == std::string::npos) ? std::string::npos : e - p);
                };
                std::fprintf(fp, "--left   %s\n", get_val("left").c_str());
                std::fprintf(fp, "--center %s\n", get_val("center").c_str());
                std::fprintf(fp, "--right  %s\n", get_val("right").c_str());
                std::fprintf(fp, "category %s\n", get_val("category").c_str());
                std::fflush(fp);
                std::fclose(fp);
            } else {
                std::cerr << "[FIRE] 无法写入 test_cpp_img_fused_fire.txt" << std::endl;
            }
        }

        std::cout << "\n[FIRE v4.0] 已输出 test_cpp_img_fused.png + test_cpp_img_fused_fire.txt" << std::endl;
        processed_data.processed_image = fused;

        std::vector<float> features;
        auto status = extract_flame_features(fused, features);
        if (status == ErrorCode::SUCCESS) {
            processed_data.features = features;
        }
    } else if (!raw_data.images.empty()) {
        cv::Mat processed_image;
        auto status = preprocess_fire_image(raw_data.images[0], processed_image);
        if (status != ErrorCode::SUCCESS) return status;
        processed_data.processed_image = processed_image;
        std::vector<float> features;
        status = extract_flame_features(processed_image, features);
        if (status != ErrorCode::SUCCESS) return status;
        processed_data.features = features;
    }
#endif

#ifdef BEARING_VIBRATION_PROJECT
    if (!raw_data.sensor_data.empty()) {
        size_t total = raw_data.sensor_data.size();
        if (total < 3 * 5000) return ErrorCode::INVALID_PARAMETER;

        int samples_per_axis = total / 3;
        std::vector<float> x_data(samples_per_axis);
        std::vector<float> y_data(samples_per_axis);
        std::vector<float> z_data(samples_per_axis);
        std::copy(raw_data.sensor_data.begin(),
                  raw_data.sensor_data.begin() + samples_per_axis,
                  x_data.begin());
        std::copy(raw_data.sensor_data.begin() + samples_per_axis,
                  raw_data.sensor_data.begin() + 2 * samples_per_axis,
                  y_data.begin());
        std::copy(raw_data.sensor_data.begin() + 2 * samples_per_axis,
                  raw_data.sensor_data.end(),
                  z_data.begin());

        cv::Mat img_x, img_y, img_z;
        auto status = compute_cwt_image(x_data, img_x);
        if (status != ErrorCode::SUCCESS) return status;
        status = compute_cwt_image(y_data, img_y);
        if (status != ErrorCode::SUCCESS) return status;
        status = compute_cwt_image(z_data, img_z);
        if (status != ErrorCode::SUCCESS) return status;

        img_x = enhance_before_fusion(img_x);
        img_y = enhance_before_fusion(img_y);
        img_z = enhance_before_fusion(img_z);

        std::vector<cv::Mat> gray_f32(3);
        img_x.convertTo(gray_f32[0], CV_32F);
        img_y.convertTo(gray_f32[1], CV_32F);
        img_z.convertTo(gray_f32[2], CV_32F);

        cv::Mat fused = ccwf_fuse(gray_f32);
        fused = postprocess_fused(fused);

        cv::imwrite("test_cpp_img_fused.png", fused);

        if (raw_data.source_name.rfind("BEARING_PARAM|", 0) == 0) {
            FILE* fp = std::fopen("test_cpp_img_fused_bearing.txt", "w");
            if (fp) {
                std::string s = raw_data.source_name;
                auto get_val = [&](const std::string& key) -> std::string {
                    auto p = s.find(key + "=");
                    if (p == std::string::npos) return "";
                    p += key.size() + 1;
                    auto e = s.find("|", p);
                    return s.substr(p, (e == std::string::npos) ? std::string::npos : e - p);
                };
                std::fprintf(fp, "--csv        %s\n", get_val("csv").c_str());
                std::fprintf(fp, "--category   %s\n", get_val("category").c_str());
                std::fprintf(fp, "--start_row  %s\n", get_val("start_row").c_str());
                std::fflush(fp);
                std::fclose(fp);
            } else {
                std::cerr << "[BEARING] 无法写入 test_cpp_img_fused_bearing.txt" << std::endl;
            }
        }

        std::cout << "\n[BEARING v4.0] 已输出 test_cpp_img_fused.png + test_cpp_img_fused_bearing.txt" << std::endl;

        processed_data.processed_image = fused;
        std::vector<float> features;
        status = extract_vibration_features(raw_data.sensor_data, features);
        if (status == ErrorCode::SUCCESS) {
            processed_data.features = features;
        }
    }
#endif

    if (!processed_data.features.empty()) {
        processed_data.stats.mean =
            std::accumulate(processed_data.features.begin(),
                            processed_data.features.end(), 0.0f)
            / processed_data.features.size();
        float variance = 0;
        for (float v : processed_data.features) {
            variance += (v - processed_data.stats.mean)
                      * (v - processed_data.stats.mean);
        }
        processed_data.stats.std_dev = std::sqrt(
            variance / processed_data.features.size());
        processed_data.stats.min = *std::min_element(
            processed_data.features.begin(), processed_data.features.end());
        processed_data.stats.max = *std::max_element(
            processed_data.features.begin(), processed_data.features.end());
        processed_data.stats.energy = std::accumulate(
            processed_data.features.begin(), processed_data.features.end(), 0.0f,
            [](float s, float v) { return s + v * v; });
    }
    return ErrorCode::SUCCESS;
}

ErrorCode DataProcessingFramework::extract_features(const RawData& raw_data, std::vector<float>& features) {
    (void)raw_data; (void)features;
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode DataProcessingFramework::augment_data(RawData& data) {
    (void)data;
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode DataProcessingFramework::fuse_data(const std::vector<RawData>& multi_source_data, RawData& fused_data) {
    (void)multi_source_data; (void)fused_data;
    return ErrorCode::NOT_IMPLEMENTED;
}

#ifdef FIRE_DETECTION_PROJECT
ErrorCode DataProcessingFramework::preprocess_fire_image(const cv::Mat& image, cv::Mat& output_224x224x3) {
    cv::Mat resized, normalized;
    cv::resize(image, resized, cv::Size(224, 224));
    resized.convertTo(normalized, CV_32F, 1.0/255.0);
    cv::Mat channels[3];
    cv::split(normalized, channels);
    for (int i = 0; i < 3; ++i) {
        channels[i] = (channels[i] - config_.image.mean[i]) / config_.image.std[i];
    }
    cv::merge(channels, 3, output_224x224x3);
    return ErrorCode::SUCCESS;
}

ErrorCode DataProcessingFramework::extract_flame_features(const cv::Mat& image, std::vector<float>& features) {
    cv::Scalar mean, stddev;
    cv::meanStdDev(image, mean, stddev);
    features.push_back(mean[0]);
    features.push_back(stddev[0]);
    return ErrorCode::SUCCESS;
}
#endif

#ifdef BEARING_VIBRATION_PROJECT

// ============================================================================
// [v15.0] next_fast_len：返回最小的 2^a × 3^b × 5^c × 7^d × 11^e >= n
//
// 与 scipy.fft.next_fast_len（pocketfft）完全一致，22/22 测试用例匹配。
// pywt conv 方法通过 scipy.signal.fftconvolve 内部调用此逻辑确定 FFT 尺寸。
//
// v14.0 用 next_pow2，导致 FFT 尺寸偏大（最多 +78%），
// IFFT 浮点路径偏离 Python → SSIM=0.879 的根本原因之一。
// ============================================================================
static int next_fast_len(int n) {
    if (n <= 1) return 1;

    // 以 next_pow2(n) 作为安全上界
    int pow2 = 1;
    while (pow2 < n) pow2 <<= 1;
    int best = pow2;

    // 枚举所有 2^a × 3^b × 5^c × 7^d × 11^e，找最小的 >= n
    for (long long p11 = 1; p11 <= (long long)best; p11 *= 11) {
        for (long long p711 = p11; p711 <= (long long)best; p711 *= 7) {
            for (long long p5711 = p711; p5711 <= (long long)best; p5711 *= 5) {
                for (long long p35711 = p5711; p35711 <= (long long)best; p35711 *= 3) {
                    long long p = p35711;
                    while (p < (long long)n) p <<= 1;
                    if (p <= (long long)best && (int)p < best) {
                        best = (int)p;
                    }
                }
            }
        }
    }
    return best;
}

// ============================================================================
// [v17.0] compute_cwt_image
//
// 在 v16.0 基础上修复三处与 pywt 实测行为不一致的 bug：
//
// [v17.0 FIX-1] N_psi：1025 → 1024
//   实测 pywt.integrate_wavelet('cmor1.5-1', precision=10) 返回 1024 点，
//   不是 2^10+1=1025。C++ 之前用 1025 导致：
//     · dx = 16/1024（正好对），但 int_psi 多算一个点（k=1024 处）
//     · j_val 的分母 (N_psi-1) = 1024，而 Python 用 1023
//   修复：N_psi = 1024，dx = 16.0/(N_psi-1) = 16/1023
//
// [v17.0 FIX-2] j_len：移除 sd_is_int 分支
//   Python pywt 直接：j_len = int(np.floor(sd)) + 1
//   C++ 之前对非整数 sd 多加 1，导致部分尺度的 j_len 偏大，
//   sz = next_fast_len(n+j_len-1) 偏大，卷积结果偏移。
//   修复：j_len = static_cast<int>(std::floor(sd)) + 1（无条件）
//
// [v17.0 FIX-3] j_val 分母：(N_psi-1) 随 N_psi 同步修正
//   N_psi=1024 → 分母 = 1023，与 Python j[k] = int(k * 1023 / sd) 对齐
//   （Python 实际：j = np.floor(np.arange(j_len) / sd * (len(int_psi)-1)).astype(int)
//    len(int_psi)-1 = 1023）
//
// 累计修复列表（v15 + v16 + v17）：
//   1. next_pow2 → next_fast_len（11-smooth）       [v15.0]
//   2. float64 abs → float32 截断后 abs              [v16.0]
//   3. N_psi 1025→1024，j_len floor，j_val 分母 1023 [v17.0]
// ============================================================================
ErrorCode DataProcessingFramework::compute_cwt_image(
    const std::vector<float>& signal,
    cv::Mat& output_image)
{
    static bool version_printed = false;
    if (!version_printed) {
        std::cerr << "[CWT v17.2] next_fast_len + N_psi=1024 + j_len=floor(sd)+1"
                     " + abs(Re(coef)) [isrealobj fix]\n";
        version_printed = true;
    }

    const int n = static_cast<int>(signal.size());
    if (n <= 0) return ErrorCode::INVALID_PARAMETER;

    // ① 预加重滤波（α=0.97）
    // 模拟 Python float32 截断：float64 计算 → cast to float32 → back to float64
    std::vector<double> sig(n);
    sig[0] = static_cast<double>(signal[0]);
    for (int i = 1; i < n; ++i) {
        const float pre_f32 = static_cast<float>(
            static_cast<double>(signal[i]) - 0.97 * static_cast<double>(signal[i-1]));
        sig[i] = static_cast<double>(pre_f32);
    }

    // ② CWT 参数
    const int    totalscal = config_.signal.cwt_scales;       // 128
    const double fc        = config_.signal.cwt_center_freq;  // 1.0
    const double B         = config_.signal.bandwidth;        // 1.5
    if (totalscal <= 0) return ErrorCode::INVALID_PARAMETER;

    const double cparam = 2.0 * fc * totalscal;
    std::vector<double> scales_vec(totalscal);
    for (int i = 0; i < totalscal; ++i)
        scales_vec[i] = cparam / static_cast<double>(totalscal - i);

    // ③ 生成 int_psi（[v17.0 FIX-1] N_psi=1024，precision=10，保留复数）
    //
    // pywt.integrate_wavelet('cmor1.5-1', precision=10) 实测返回 1024 点。
    // pywt 源码：N = 2^precision = 1024，不是 2^precision+1。
    // dx = (x_max - x_min) / (N - 1) = 16 / 1023
    // int_psi = conj(cumsum(psi) * dx)，实部不变，虚部取反
    const int    N_psi    = 1024;                  // [v17.0 FIX-1] 1025 → 1024
    const double dx       = 16.0 / (N_psi - 1);   // 16 / 1023
    const double norm_psi = 1.0 / std::sqrt(M_PI * B);

    std::vector<double> int_psi_re(N_psi), int_psi_im(N_psi);
    {
        double cum_re = 0.0, cum_im = 0.0;
        for (int k = 0; k < N_psi; ++k) {
            const double t  = -8.0 + k * dx;
            const double g  = std::exp(-t * t / B);
            cum_re += norm_psi * g * std::cos(2.0 * M_PI * fc * t) * dx;
            cum_im += norm_psi * g * std::sin(2.0 * M_PI * fc * t) * dx;
            int_psi_re[k] =  cum_re;
            int_psi_im[k] = -cum_im;   // conj
        }
    }

    // ④ CWT 系数矩阵 (totalscal × n)
    cv::Mat coeffs(totalscal, n, CV_32F, cv::Scalar(0.0f));

    // 信号 FFT 缓存（不同 sz 各算一次）
    std::map<int, std::pair<std::vector<double>, std::vector<double>>> sig_fft_cache;

    auto get_sig_fft = [&](int sz) -> const std::pair<std::vector<double>, std::vector<double>>& {
        auto it = sig_fft_cache.find(sz);
        if (it != sig_fft_cache.end()) return it->second;

        fftw_complex* buf_in  = (fftw_complex*)fftw_malloc(sizeof(fftw_complex) * sz);
        fftw_complex* buf_out = (fftw_complex*)fftw_malloc(sizeof(fftw_complex) * sz);
        for (int k = 0; k < sz; ++k) {
            buf_in[k][0] = (k < n) ? sig[k] : 0.0;
            buf_in[k][1] = 0.0;
        }
        fftw_plan p = fftw_plan_dft_1d(sz, buf_in, buf_out, FFTW_FORWARD, FFTW_ESTIMATE);
        fftw_execute(p);
        fftw_destroy_plan(p);
        fftw_free(buf_in);

        std::vector<double> re(sz), im(sz);
        for (int k = 0; k < sz; ++k) {
            re[k] = buf_out[k][0];
            im[k] = buf_out[k][1];
        }
        fftw_free(buf_out);

        sig_fft_cache[sz] = {std::move(re), std::move(im)};
        return sig_fft_cache[sz];
    };

    for (int s_idx = 0; s_idx < totalscal; ++s_idx) {
        const double scale  = scales_vec[s_idx];
        const double sqrt_s = std::sqrt(scale);

        // a. j_len：[v17.0 FIX-2] 直接 floor(sd)+1，移除 sd_is_int 分支
        //
        // Python pywt：
        //   j = np.arange(-np.floor((len(int_psi)-1)/2), np.floor((len(int_psi)-1)/2)+2)
        //   j *= scale * (len(int_psi)-1) / (N_psi-1) / (x[-1]-x[0])
        //   但对于 cwt 的 j_len，等效为：
        //   j_len = int(np.floor(sd)) + 1  where sd = scale * psi_domain
        const double psi_domain = 16.0;
        const double sd         = scale * psi_domain;
        const int    j_len      = static_cast<int>(std::floor(sd)) + 1;  // [v17.0 FIX-2]

        // b. [v15.0] next_fast_len 匹配 scipy.fft.next_fast_len（11-smooth）
        const int sz = next_fast_len(n + j_len - 1);

        // c. 获取信号 FFT（缓存）
        const auto& [X_re, X_im] = get_sig_fft(sz);

        // d. 构建 reversed complex int_psi_scale
        //
        // Python pywt:
        //   j_f = np.arange(j_len) / sd * (N_psi - 1)   # float indices
        //   j   = np.floor(j_f).astype(int)              # floor → int
        //   j   = np.clip(j, 0, N_psi - 1)
        //   wav = int_psi[j][::-1]                       # reversed
        //
        // [v17.0 FIX-3] 分母 (N_psi-1) = 1023（N_psi=1024）
        // C++ truncation == Python floor for non-negative values ✓
        fftw_complex* wav = (fftw_complex*)fftw_malloc(sizeof(fftw_complex) * sz);
        for (int p = 0; p < sz; ++p) {
            if (p >= j_len) {
                wav[p][0] = 0.0;
                wav[p][1] = 0.0;
            } else {
                // reversed index: forward index = j_len-1-p
                const int fwd = j_len - 1 - p;
                const int j_val_raw = (j_len <= 1) ? 0 :
                    static_cast<int>(
                        static_cast<double>(fwd) / sd * (N_psi - 1));  // [v17.0 FIX-3]
                const int j_val = std::min(j_val_raw, N_psi - 1);
                wav[p][0] = int_psi_re[j_val];
                wav[p][1] = int_psi_im[j_val];
            }
        }

        // e. 小波 FFT
        fftw_complex* W = (fftw_complex*)fftw_malloc(sizeof(fftw_complex) * sz);
        {
            fftw_plan p = fftw_plan_dft_1d(sz, wav, W, FFTW_FORWARD, FFTW_ESTIMATE);
            fftw_execute(p);
            fftw_destroy_plan(p);
        }
        fftw_free(wav);

        // f. 频域乘法
        fftw_complex* prod = (fftw_complex*)fftw_malloc(sizeof(fftw_complex) * sz);
        for (int k = 0; k < sz; ++k) {
            prod[k][0] = X_re[k] * W[k][0] - X_im[k] * W[k][1];
            prod[k][1] = X_re[k] * W[k][1] + X_im[k] * W[k][0];
        }
        fftw_free(W);

        // g. IFFT
        fftw_complex* conv_buf = (fftw_complex*)fftw_malloc(sizeof(fftw_complex) * sz);
        {
            fftw_plan p = fftw_plan_dft_1d(sz, prod, conv_buf, FFTW_BACKWARD, FFTW_ESTIMATE);
            fftw_execute(p);
            fftw_destroy_plan(p);
        }
        fftw_free(prod);

        // h. 提取 CWT 系数
        //
        // pywt 完整流程（v17.2 精确复现）：
        //
        //   conv_py[k]  = conv_fftw[k] / sz                     （归一化）
        //   diff_py[k]  = conv_py[k+1] - conv_py[k]             （差分，复数）
        //   coef_f64[j] = -sqrt_s * diff_py[d+j]                （float64 复数）
        //   coef_f32[j] = coef_f64[j].astype(complex64)         （float32 截断）
        //
        //   [v17.2 关键修复] pywt 对实数信号使用复数小波的行为：
        //     if np.isrealobj(data):          ← signal 是 float32 → 满足！
        //         coef = coef.real            ← 只取实部！丢弃虚部！
        //     output = np.abs(coef)           ← np.abs(float32) = fabsf(coef.real)
        //
        //   v16.0 的错误：np.abs(complex64) = sqrt(re²+im²)（复数模）
        //   正确做法：    np.abs(float32)  = |re|（绝对值）
        //
        //   两者差异：虚部不为零时 sqrt(re²+im²) > |re|，
        //   NORM_MINMAX 消除全局比例，但改变局部相对幅度 → 竖纹错位。
        //
        // d = floor((j_len-1)/2)，norm_factor = sz
        const int    d           = (j_len - 1) / 2;
        const double norm_factor = static_cast<double>(sz);

        // 防御性验证：确保 d+n 不越界（d + n - 1 + 1 < sz）
        // 理论上 sz = next_fast_len(n + j_len - 1) >= n + j_len - 1
        // d = (j_len-1)/2，d + n + 1 <= (j_len-1)/2 + n + 1 <= n + j_len - 1 < sz ✓
        // 但仍加边界保护，防止极端浮点情况
        if (d + n >= sz) {
            std::cerr << "[CWT] Warning: idx out of range s_idx=" << s_idx
                      << " d=" << d << " n=" << n << " sz=" << sz
                      << " j_len=" << j_len << std::endl;
            fftw_free(conv_buf);
            continue;
        }

        float* row = coeffs.ptr<float>(s_idx);
        for (int j_out = 0; j_out < n; ++j_out) {
            const int idx_a = d + j_out;
            const int idx_b = d + j_out + 1;

            // float64 差分，除以 sz 归一化（只取实部，虚部丢弃）
            const double re_diff = (conv_buf[idx_b][0] - conv_buf[idx_a][0]) / norm_factor;

            // [v17.2] 先乘 -sqrt_s（float64），截断到 float32，再取绝对值
            const float coef_re = static_cast<float>(-sqrt_s * re_diff);
            row[j_out] = std::fabs(coef_re);
        }

        fftw_free(conv_buf);
    }

    // ⑤ log1p → resize(224×224) → NORM_MINMAX([0,255]) → CLAHE
    for (int r = 0; r < coeffs.rows; ++r) {
        float* row = coeffs.ptr<float>(r);
        for (int c = 0; c < coeffs.cols; ++c)
            row[c] = std::log1p(row[c]);
    }
    cv::Mat resized, normed, normed_u8;
    cv::resize(coeffs, resized, cv::Size(224, 224), 0, 0, cv::INTER_LINEAR);
    cv::normalize(resized, normed, 0, 255, cv::NORM_MINMAX);
    normed.convertTo(normed_u8, CV_8U);
    cv::Ptr<cv::CLAHE> clahe = cv::createCLAHE(3.0, cv::Size(8, 8));
    clahe->apply(normed_u8, output_image);
    return ErrorCode::SUCCESS;
}


ErrorCode DataProcessingFramework::extract_vibration_features(const std::vector<float>& vibration_data, std::vector<float>& features) {
    if (vibration_data.empty()) return ErrorCode::SUCCESS;
    float mean = std::accumulate(vibration_data.begin(), vibration_data.end(), 0.0f) / vibration_data.size();
    float variance = 0;
    float max_val = vibration_data[0];
    float min_val = vibration_data[0];
    for (float v : vibration_data) {
        variance += (v - mean) * (v - mean);
        if (v > max_val) max_val = v;
        if (v < min_val) min_val = v;
    }
    variance /= vibration_data.size();
    features.push_back(mean);
    features.push_back(std::sqrt(variance));
    features.push_back(max_val);
    features.push_back(min_val);
    return ErrorCode::SUCCESS;
}
#endif

ErrorCode DataProcessingFramework::normalize_data(std::vector<float>& data, float min_val, float max_val) {
    if (data.empty()) return ErrorCode::SUCCESS;
    float min_elem = *std::min_element(data.begin(), data.end());
    float max_elem = *std::max_element(data.begin(), data.end());
    float range = max_elem - min_elem;
    if (range < 1e-6) {
        std::fill(data.begin(), data.end(), min_val);
        return ErrorCode::SUCCESS;
    }
    for (float& v : data) {
        v = (v - min_elem) / range * (max_val - min_val) + min_val;
    }
    return ErrorCode::SUCCESS;
}

ErrorCode DataProcessingFramework::apply_noise_reduction(std::vector<float>& data) {
    if (data.size() < 3) return ErrorCode::SUCCESS;
    std::vector<float> smoothed(data.size());
    smoothed[0] = data[0];
    smoothed[data.size()-1] = data.back();
    for (size_t i = 1; i < data.size()-1; ++i) {
        smoothed[i] = (data[i-1] + data[i] + data[i+1]) / 3.0f;
    }
    data = smoothed;
    return ErrorCode::SUCCESS;
}

ErrorCode DataProcessingFramework::segment_image(const cv::Mat& image, std::vector<cv::Mat>& segments) {
    (void)image; (void)segments;
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode DataProcessingFramework::configure(const std::string& config_json) {
    (void)config_json;
    return ErrorCode::SUCCESS;
}

std::string DataProcessingFramework::get_config() const {
    return "{}";
}

ErrorCode DataProcessingFramework::SignalFilter::init_bandpass(float low_freq, float high_freq, float sample_rate) {
    (void)low_freq; (void)high_freq; (void)sample_rate;
    b_coeffs_ = {0.0675f, 0.0f, -0.1349f, 0.0f, 0.0675f};
    a_coeffs_ = {1.0f, -1.1429f, 0.4128f, 0.0f, 0.0f};
    return ErrorCode::SUCCESS;
}

ErrorCode DataProcessingFramework::SignalFilter::apply_filter(const std::vector<float>& input, std::vector<float>& output) {
    output.resize(input.size());
    for (size_t n = 0; n < input.size(); ++n) {
        float sum = 0;
        for (size_t k = 0; k < b_coeffs_.size() && k <= n; ++k) {
            sum += b_coeffs_[k] * input[n - k];
        }
        for (size_t k = 1; k < a_coeffs_.size() && k <= n; ++k) {
            sum -= a_coeffs_[k] * output[n - k];
        }
        output[n] = sum / a_coeffs_[0];
    }
    return ErrorCode::SUCCESS;
}

ErrorCode DataProcessingFramework::FeatureExtractor::extract_time_features(const std::vector<float>& data, std::vector<float>& features) {
    if (data.empty()) return ErrorCode::SUCCESS;
    float mean = std::accumulate(data.begin(), data.end(), 0.0f) / data.size();
    float rms = 0;
    float peak = 0;
    for (float v : data) {
        rms += v * v;
        if (std::abs(v) > peak) peak = std::abs(v);
    }
    rms = std::sqrt(rms / data.size());
    features.push_back(mean);
    features.push_back(rms);
    features.push_back(peak);
    return ErrorCode::SUCCESS;
}

ErrorCode DataProcessingFramework::FeatureExtractor::extract_freq_features(const std::vector<float>& data, float sample_rate, std::vector<float>& features) {
    (void)data; (void)sample_rate; (void)features;
    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode DataProcessingFramework::FeatureExtractor::extract_statistical_features(const std::vector<float>& data, std::vector<float>& features) {
    (void)data; (void)features;
    return ErrorCode::NOT_IMPLEMENTED;
}

} // namespace MultiProject