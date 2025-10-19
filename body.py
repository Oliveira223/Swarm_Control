import cv2
import mediapipe as mp
import socket
import numpy as np
import time
import os

# =========================
# Configuração UDP
# =========================
UDP_IP = "127.0.0.1"
UDP_PORT = 5005
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

# =========================
# Inicialização MediaPipe Pose
# =========================
mp_pose = mp.solutions.pose
pose = mp_pose.Pose(min_detection_confidence=0.5, min_tracking_confidence=0.5)
mp_draw = mp.solutions.drawing_utils

# =========================
# Inicialização webcam
# =========================
cap = cv2.VideoCapture(0)
cam_w, cam_h = 640, 480
cap.set(cv2.CAP_PROP_FRAME_WIDTH, cam_w)
cap.set(cv2.CAP_PROP_FRAME_HEIGHT, cam_h)

prev_time = time.time()
last_x, last_y = 0.5, 0.5  # centro padrão

while True:
    ret, frame = cap.read()
    if not ret:
        continue

    frame = cv2.flip(frame, 1)  # espelha

    rgb_frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    result = pose.process(rgb_frame)

    x_norm, y_norm = last_x, last_y  # padrão para caso não detecte

    if result.pose_landmarks:
        # landmark 15 = pulso direito, 16 = pulso esquerdo
        # vamos usar direito se disponível, senão esquerdo
        lm_right = result.pose_landmarks.landmark[15]
        lm_left  = result.pose_landmarks.landmark[16]

        if lm_right.visibility > 0.5:
            x_norm, y_norm = lm_right.x, lm_right.y
        elif lm_left.visibility > 0.5:
            x_norm, y_norm = lm_left.x, lm_left.y

        last_x, last_y = x_norm, y_norm  # salva última posição válida

        # Desenha landmarks
        mp_draw.draw_landmarks(frame, result.pose_landmarks, mp_pose.POSE_CONNECTIONS)
        cx, cy = int(x_norm * cam_w), int(y_norm * cam_h)
        cv2.circle(frame, (cx, cy), 10, (0, 255, 0), cv2.FILLED)

    # Limpa terminal e printa coordenadas
    os.system("clear")
    print(f"({x_norm:.3f}, {y_norm:.3f})")

    # Envia UDP
    message = f"{x_norm} {y_norm}"
    sock.sendto(message.encode(), (UDP_IP, UDP_PORT))

    # Mostra FPS
    curr_time = time.time()
    fps = 1.0 / (curr_time - prev_time)
    prev_time = curr_time
    cv2.putText(frame, f"FPS: {int(fps)}", (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 1, (0,255,255), 2)

    cv2.imshow("Body Tracking", frame)
    if cv2.waitKey(1) & 0xFF == 27:  # ESC para sair
        break

cap.release()
cv2.destroyAllWindows()
