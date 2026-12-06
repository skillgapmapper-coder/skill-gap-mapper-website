
FROM gcc:13

WORKDIR /app

COPY . .

RUN make web

EXPOSE 10000

CMD ["sh", "-c", "./skillgap_web data web ${PORT:-10000}"]
