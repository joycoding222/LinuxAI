# Local datasets

Raw CSV files and generated image datasets are intentionally not stored in normal Git
history. Keep the original data locally under this directory or manage it with a
dedicated artifact store/Git LFS.

The RK3588 foundation simulation expects a bearing CSV such as:

```text
datas/BearingVibration/data1_50k.csv
```

Run it with:

```bash
./build-rk3588/multi_project_system \
  --simulate datas/BearingVibration/data1_50k.csv
```

The current simulator reads the `de_normal_X`, `de_normal_Y` and `de_normal_Z`
columns and produces 5000-sample three-axis windows.

