from ultralytics import YOLO

model = YOLO('best.pt')
result = model.val(data='data_trash.yaml', split='test', imgsz=640, batch=16)
print(result)