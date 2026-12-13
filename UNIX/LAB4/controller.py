import redis

r = redis.Redis(host="broker", decode_responses=True)

parcels = [
    "Посылка #401 — Наушники, пр. Ленина, д. 24",
    "Посылка #402 — Куртка, ул. Советская, д. 45",
    "Посылка #403 — Телевизор, ул. Пушкина, д. 10",
    "Посылка #404 — Книга, ул. Киевская, д. 68"
]

print("Офис: Передаю отправления в диспетчерскую...")
for parcel in parcels:
    r.lpush("delivery_queue", parcel)

print("Офис: Ожидаю подтверждения доставки...")
for _ in range(len(parcels)):

    _, result = r.brpop("delivery_results")
    print(f"{result}")
