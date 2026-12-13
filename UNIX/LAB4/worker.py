import socket
import time
import redis

r = redis.Redis(host="broker", decode_responses=True)
me = socket.gethostname() 
inflight = f"processing:{me}" 

while r.lmove(inflight, "delivery_queue", "RIGHT", "RIGHT"):
    pass

while True:
    task = r.blmove("delivery_queue", inflight, 0, "RIGHT", "LEFT")
    
    if not task:
        continue
        
    print(f"Курьер {me} доставляет: {task}")
    time.sleep(2)
    
    result_text = f"[ДОСТАВЛЕНО] {task} (курьер {me})"
    
    pipe = r.pipeline(transaction=True)
    pipe.lpush("delivery_results", result_text)
    pipe.lrem(inflight, 1, task)
    pipe.execute()
