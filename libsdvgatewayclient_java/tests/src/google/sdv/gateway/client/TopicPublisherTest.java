/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package google.sdv.gateway.client;

import static com.google.common.truth.Truth.assertThat;

import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;

import androidx.test.runner.AndroidJUnit4;

import com.android.sdv.sdvgrpclibrary.TirePressure;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.mockito.ArgumentCaptor;

import java.io.ByteArrayOutputStream;

@RunWith(AndroidJUnit4.class)
public class TopicPublisherTest {
    private final UnitType tirePressureUnitType =
            new UnitType(
                    /* sdvPackageName= */ "com.android.sdv.samples.gateway",
                    /* serviceBundleName= */ "", // unused/deprecated
                    /* typeName= */ "TirePressure");

    @Test
    public void create_callsCreatePublicationOnComms() throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        SdvComms.Publisher mockPublisher = mock(SdvComms.Publisher.class);

        ArgumentCaptor<PublisherUnitMetadata> metadataCaptor =
                ArgumentCaptor.forClass(PublisherUnitMetadata.class);

        when(mockComms.createPublication(
                        eq("some-tire-pressure"),
                        eq(tirePressureUnitType),
                        metadataCaptor.capture()))
                .thenReturn(mockPublisher);

        TopicPublisherDescriptor<TirePressure> descriptor =
                new TopicPublisherDescriptor.Builder<TirePressure>()
                        .setTopicName("some-tire-pressure")
                        .setMessageName("com.android.sdv.samples.gateway.TirePressure")
                        .setMaxMessageSizeBytes(100)
                        .setCapacity(10)
                        .build();

        TopicPublisher<TirePressure> topicPublisher = TopicPublisher.create(mockComms, descriptor);

        assertThat(topicPublisher).isNotNull();
        verify(mockComms)
                .createPublication(eq("some-tire-pressure"), eq(tirePressureUnitType), any());

        PublisherUnitMetadata metadata = metadataCaptor.getValue();
        assertThat(metadata.topicName).isEqualTo("some-tire-pressure");
        assertThat(metadata.messageSizeBytes).isEqualTo(100);
        assertThat(metadata.messageCount).isEqualTo(10);
    }

    @Test
    public void publish_callsPublishOnUnderlyingPublisher() throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        SdvComms.Publisher mockPublisher = mock(SdvComms.Publisher.class);

        when(mockComms.createPublication(any(), any(), any())).thenReturn(mockPublisher);

        TopicPublisherDescriptor<TirePressure> descriptor =
                new TopicPublisherDescriptor.Builder<TirePressure>()
                        .setTopicName("some-tire-pressure")
                        .setMessageName("com.android.sdv.samples.gateway.TirePressure")
                        .setMaxMessageSizeBytes(100)
                        .build();

        TopicPublisher<TirePressure> topicPublisher = TopicPublisher.create(mockComms, descriptor);

        TirePressure message = TirePressure.newBuilder().setPressure(32).build();
        topicPublisher.publish(message);

        ByteArrayOutputStream expectedBytes = new ByteArrayOutputStream();
        message.writeDelimitedTo(expectedBytes);

        verify(mockPublisher).publish(eq(expectedBytes.toByteArray()));
    }

    @Test
    public void dispose_callsDestroyPublicationOnUnderlyingPublisher() throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        SdvComms.Publisher mockPublisher = mock(SdvComms.Publisher.class);

        when(mockComms.createPublication(any(), any(), any())).thenReturn(mockPublisher);

        TopicPublisherDescriptor<TirePressure> descriptor =
                new TopicPublisherDescriptor.Builder<TirePressure>()
                        .setTopicName("some-tire-pressure")
                        .setMessageName("com.android.sdv.samples.gateway.TirePressure")
                        .setMaxMessageSizeBytes(100)
                        .build();

        TopicPublisher<TirePressure> topicPublisher = TopicPublisher.create(mockComms, descriptor);

        topicPublisher.dispose();

        verify(mockPublisher).destroyPublication();
    }
}
