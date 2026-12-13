CFLAGS = -std=c11 -Wall -Wextra -Werror -I../src/espnow_proto -I../src/bsp

.PHONY: test clean
test: test_proto test_sched test_cluster test_track
	./test_proto
	./test_sched
	./test_cluster
	./test_track

test_proto: test_proto.c ../src/espnow_proto/espnow_proto.c ../src/espnow_proto/espnow_proto.h
	gcc $(CFLAGS) -o $@ test_proto.c ../src/espnow_proto/espnow_proto.c

test_sched: test_sched.c ../src/bsp/bsp_sched.c ../src/bsp/bsp_sched.h
	gcc $(CFLAGS) -o $@ test_sched.c ../src/bsp/bsp_sched.c

test_cluster: test_cluster.c ../src/radar/radar_parser.c ../src/radar/radar_parser.h
	gcc $(CFLAGS) -I../src/radar -o $@ test_cluster.c ../src/radar/radar_parser.c

test_track: test_track.c ../src/radar/radar_track.c ../src/radar/radar_track.h ../src/radar/radar_parser.h
	gcc $(CFLAGS) -I../src/radar -o $@ test_track.c ../src/radar/radar_track.c -lm

clean:
	rm -f test_proto test_sched test_cluster test_track
