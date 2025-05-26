from selenium import webdriver
from selenium.webdriver.chrome.options import Options
from selenium.webdriver.common.by import By
import time
import json
import requests

VEHICLEVIEW_URL = "http://localhost:8081/recordings"

print("Vechicle View avaialbility...")
for attempt in range(10):
    try:
        res = requests.get(VEHICLEVIEW_URL, timeout=2)
        if res.status_code == 200:
            print("VehicleView GUI is on.")
            break
    except requests.exceptions.RequestException:
        print(f"[{attempt+1}/10] VehicleView not on, retrying...")
        time.sleep(2)
else:
    raise RuntimeError("VehicleView didnt work on localhost:8081")

options = Options()
options.add_argument("--headless")
options.add_argument("--no-sandbox")
options.add_argument("--disable-dev-shm-usage")

driver = webdriver.Chrome(options=options)
driver.set_window_size(1280, 720)

driver.get(VEHICLEVIEW_URL)

for attempt in range(10):
    play_buttons = driver.find_elements(By.ID, "playFile")
    if play_buttons:
        play_buttons[0].click()
        print("Clicked first play button.")
        time.sleep(5)
        break
    else:
        print(f"[{attempt+1}/10] No play buttons yet, retrying...")
        time.sleep(2)
else:
    print("No video play buttons found after retries.")

driver.quit()
