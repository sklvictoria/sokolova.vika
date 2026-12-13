FROM python:3.11-slim
WORKDIR /
RUN pip install redis
COPY controller.py worker.py /
