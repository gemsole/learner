"""YOLOv8 垃圾检测模型训练脚本。

数据集：trash/TrashNet++-jCDBig/YOLO Formet（7 类）
用法：python train.py
"""


from ultralytics import YOLO

yaml = 'data_trash.yaml'

model = YOLO('yolov8n.pt')
results = model.train(
    yaml,
    epochs=100,
    imgsz=640,
    batch=16,
    patience=20,
    lr0=0.01,
    workers=4,
    seed=417,
    plots=True)
model.save('best.pt')
