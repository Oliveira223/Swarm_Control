import cv2
import mediapipe as mp
import socket
import numpy as np
import time
import os

# Configuração UDP
UDP_IP = "127.0.0.1"
UDP_PORT = 5005
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

# Inicialização MediaPipe Hands
mp_hands = mp.solutions.hands
hands = mp_hands.Hands(max_num_hands=1,
                       min_detection_confidence=0.7,
                       min_tracking_confidence=0.7)
mp_draw = mp.solutions.drawing_utils

# Inicialização webcam
cap = cv2.VideoCapture(0)
cam_w, cam_h = 640, 480
cap.set(cv2.CAP_PROP_FRAME_WIDTH, cam_w)
cap.set(cv2.CAP_PROP_FRAME_HEIGHT, cam_h)

prev_time = time.time()
last_x, last_y = 0.5, 0.5  # última posição válida

while True:
    ret, frame = cap.read()
    if not ret:
        continue

    frame = cv2.flip(frame, 1)
    rgb_frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    result = hands.process(rgb_frame)

    if result.multi_hand_landmarks:
        hand = result.multi_hand_landmarks[0]

        # Pegando a posição do "punho" aproximado: média dos landmarks do pulso (0) + base dos dedos (5, 9, 13, 17)
        xs = [hand.landmark[i].x for i in [0,5,9,13,17]]
        ys = [hand.landmark[i].y for i in [0,5,9,13,17]]
        x_norm = sum(xs)/len(xs)
        y_norm = sum(ys)/len(ys)

        last_x, last_y = x_norm, y_norm  # atualiza última posição válida

        # Desenhar landmarks (opcional)
        mp_draw.draw_landmarks(frame, hand, mp_hands.HAND_CONNECTIONS)

        # Círculo verde no "punho"
        cx, cy = int(x_norm * cam_w), int(y_norm * cam_h)
        cv2.circle(frame, (cx, cy), 10, (0,255,0), cv2.FILLED)

        # Limpa terminal e printa coordenadas
        os.system("clear")
        print(f"({x_norm:.3f}, {y_norm:.3f})")

        # Envia UDP
        message = f"{x_norm} {y_norm}"
        sock.sendto(message.encode(), (UDP_IP, UDP_PORT))

    cv2.imshow("Hand Tracking", frame)
    if cv2.waitKey(1) & 0xFF == 27:  # ESC para sair
        break

cap.release()
cv2.destroyAllWindows()
