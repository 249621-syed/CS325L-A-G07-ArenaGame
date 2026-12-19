# Arena Game (G7). `make` builds every program that does not need Qt into ./bin.
# `make qt` builds the Qt window (needs qtbase5-dev: sudo apt install qtbase5-dev qt5-qmake).
$(shell mkdir -p bin)
CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -pthread -Iapp -Iextra-feature -Imodule1-249621-gameserver -Imodule2-249620-playerclient
M1 = module1-249621-gameserver
M2 = module2-249620-playerclient
EX = extra-feature

all: bin/g7_server bin/g7_client bin/match_worker bin/pickup_spawner bin/replay_recorder \
     bin/experiment_sched bin/experiment_cache bin/bench_roomstop

bin/g7_server: $(M1)/server_main.c $(M1)/server.c $(M1)/cmdsched.c $(EX)/room_control.c
	$(CC) $(CFLAGS) -o $@ $^
bin/g7_client: $(M2)/client_main.c $(M2)/client.c $(M2)/tilecache.c
	$(CC) $(CFLAGS) -o $@ $^
bin/match_worker: $(M1)/match_worker.c
	$(CC) $(CFLAGS) -o $@ $^
bin/pickup_spawner: $(M1)/pickup_spawner.c
	$(CC) $(CFLAGS) -o $@ $^
bin/replay_recorder: $(M2)/replay_recorder.c
	$(CC) $(CFLAGS) -o $@ $^
bin/experiment_sched: $(M1)/experiment_sched.c $(M1)/cmdsched.c
	$(CC) $(CFLAGS) -o $@ $^
bin/experiment_cache: $(M2)/experiment_cache.c $(M2)/tilecache.c
	$(CC) $(CFLAGS) -o $@ $^
bin/bench_roomstop: $(EX)/bench_roomstop.c $(EX)/room_control.c
	$(CC) $(CFLAGS) -o $@ $^

qt: all
	mkdir -p build && cd build && qmake ../app/arena.pro && $(MAKE)

graphs: all
	./bin/experiment_sched > graphs/sched.csv
	./bin/experiment_cache > graphs/cache.csv
	./bin/bench_roomstop   > graphs/roomstop.csv
	python3 graphs/plot.py

clean:
	rm -rf bin/* build
